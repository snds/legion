FString APlanetScaleGlobe::StartFlight(const FString& Route,double Duration,bool MeasureTransitions){
    if(!Work||!Usable(Work->View,GetWorld())||!FMath::IsFinite(Duration)||Duration<5||Duration>60)
        return TEXT("{\"error\":\"Unlocked perspective viewport and duration 5..60 seconds required\"}");
    if(Work->Flight&&(Work->Flight->State==TEXT("running")||Work->Flight->State==TEXT("warming")))
        return TEXT("{\"error\":\"Flight already active\"}");
    if(Work->ProbeFuture.IsValid())return TEXT("{\"error\":\"Previous transition probe pending\"}");
    Work->ProbeView=FScaleProbeView();
    auto F=MakeShared<FScaleFlight,ESPMode::ThreadSafe>();F->MeasureTransitions=MeasureTransitions;F->Route=Route;F->Duration=Duration;
    if(Route==TEXT("stationary")){F->StartPose=FVector(89.85,0,500);F->EndPose=F->StartPose;}
    else if(Route==TEXT("descent")){F->StartPose=FVector(89.85,0,20000000);F->EndPose=FVector(89.85,0,500);}
    else if(Route==TEXT("edge")){F->StartPose=FVector(0,44.8,500);F->EndPose=FVector(0,45.2,500);}
    else if(Route==TEXT("corner")){F->StartPose=FVector(35.06438968,44.8,500);F->EndPose=FVector(35.46438968,45.2,500);}
    else if(Route==TEXT("pole")){F->StartPose=FVector(89.8,0,500);F->EndPose=FVector(89.8,180,500);}
    else return TEXT("{\"error\":\"Unknown route\"}");
    Work->Observer.Reset();Work->Flight=F;F->Requested=FPlatformTime::Seconds();
    FString Error;Travel(F->StartPose.X,F->StartPose.Y,F->StartPose.Z,Error);
    Work->Observer=FSceneViewExtensions::NewExtension<FScaleFlightObserver>(this,Work->View->Viewport,F);
    return TEXT("{\"state\":\"warming\"}");
}
void APlanetScaleGlobe::AdvanceFlight(){
    auto F=Work->Flight;if(!F)return;
    const double Now=FPlatformTime::Seconds();
    if(F->State==TEXT("warming")){
        if(Now-F->Requested>15){F->State=TEXT("aborted: warmup deadline");return;}
        if(Now-F->Requested<2||!Work->Committed||Work->Future.IsValid()||Work->Upload)return;
        F->Started=Now;F->State=TEXT("running");FScopeLock Lock(&F->Mutex);F->Recording=true;
    }
    if(F->State!=TEXT("running"))return;
    double T=FMath::Clamp((Now-F->Started)/F->Duration,0.0,1.0);
    // Smooth travel endpoints, spherical surface interpolation, logarithmic descent.
    const double U=T*T*(3-2*T);
    auto A=planet::scale::unit(planet::scale::position(F->StartPose.X,F->StartPose.Y,0));
    auto B=planet::scale::unit(planet::scale::position(F->EndPose.X,F->EndPose.Y,0));
    const double Angle=FMath::Acos(FMath::Clamp(planet::scale::dot(A,B),-1.0,1.0));
    auto D=Angle<1e-8?A:planet::scale::unit(A*(FMath::Sin((1-U)*Angle)/FMath::Sin(Angle))+B*(FMath::Sin(U*Angle)/FMath::Sin(Angle)));
    const double Lat=FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(D.z,-1.0,1.0))),Lon=FMath::RadiansToDegrees(FMath::Atan2(D.y,D.x));
    const double Alt=FMath::Exp(FMath::Lerp(FMath::Loge(F->StartPose.Z),FMath::Loge(F->EndPose.Z),U));
    const FVector Requested=Work->LastRequested;FString Error;
    if(!Travel(Lat,Lon,Alt,Error)){FScopeLock Lock(&F->Mutex);F->Recording=false;F->State=TEXT("aborted: travel refused");return;}
    Work->LastRequested=Requested; // Motion uses the normal movement threshold, not forced rebuilds.
    if(T>=1){FScopeLock Lock(&F->Mutex);F->Recording=false;F->State=TEXT("completed");F->Finished=Now;}
}
void APlanetScaleGlobe::ObserveScaleView(FSceneViewFamily& Family){
    if(!Work||!Work->Flight||Work->Flight->State!=TEXT("running"))return;
    auto& F=*Work->Flight;const auto* V=Family.Views[0];
    ++F.Submissions;F.Width=V->UnscaledViewRect.Width();F.Height=V->UnscaledViewRect.Height();
    if(F.MeasureTransitions){
        FScaleProbeView PV;PV.Camera=Source(V->ViewMatrices.GetViewOrigin());PV.Seconds=FPlatformTime::Seconds();PV.Frame=Family.FrameNumber;PV.Width=F.Width;PV.Height=F.Height;PV.Valid=true;
        for(int32 Y=0;Y<5;++Y)for(int32 X=0;X<9;++X){
            const FVector4 H=V->ViewMatrices.GetInvViewProjectionMatrix().TransformFVector4(FVector4(-0.9+X*0.225,-0.9+Y*0.45,1,1));
            if(!FMath::IsFinite(H.W)||FMath::Abs(H.W)<1e-12){PV.Valid=false;continue;}
            const auto D=Source(FVector(H.X,H.Y,H.Z)/H.W)-PV.Camera;
            const double L=planet::scale::length(D);
            if(!FMath::IsFinite(L)||L<1e-12){PV.Valid=false;continue;}
            PV.Directions.push_back(D*(1.0/L));
        }
        PV.Valid=PV.Valid&&PV.Directions.size()==45;Work->ProbeView=std::move(PV);
    }
    const double Now=FPlatformTime::Seconds();if(Now<F.NextRow)return;F.NextRow=Now+0.1;
    if(F.Views.Num()>=1000)return;
    auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("seconds"),Now-F.Started);
    Row->SetNumberField(TEXT("frame"),Family.FrameNumber);Row->SetNumberField(TEXT("publication"),PublishedRevisions);
    const auto Cam=Source(V->ViewMatrices.GetViewOrigin());
    auto VecJson=[](planet::scale::Vec P){TArray<TSharedPtr<FJsonValue>> A;A.Add(MakeShared<FJsonValueNumber>(P.x));A.Add(MakeShared<FJsonValueNumber>(P.y));A.Add(MakeShared<FJsonValueNumber>(P.z));return A;};
    Row->SetArrayField(TEXT("camera_m"),VecJson(Cam));Row->SetNumberField(TEXT("altitude_reference_m"),planet::scale::length(Cam)-planet::scale::radius_m);
    Row->SetNumberField(TEXT("committed_camera_age_ms"),(Now-Work->CommittedRequest)*1000);
    Row->SetBoolField(TEXT("pending"),Work->Future.IsValid()||bool(Work->Upload));
    if(Work->Committed){Row->SetArrayField(TEXT("committed_camera_m"),VecJson(Work->Committed->camera_m));Row->SetNumberField(TEXT("camera_distance_from_committed_m"),planet::scale::length(Cam-Work->Committed->camera_m));}
    F.Views.Add(MakeShared<FJsonValueObject>(Row));
}
FString APlanetScaleGlobe::FlightResult()const{
    if(!Work||!Work->Flight)return TEXT("{\"state\":\"absent\"}");
    const auto& F=*Work->Flight;auto O=MakeShared<FJsonObject>();
    O->SetStringField(TEXT("state"),F.State);O->SetStringField(TEXT("route"),F.Route);
    O->SetStringField(TEXT("measurement"),TEXT("Bound viewport render-thread post-view-family callback cadence; not GPU timing, presentation or display scan-out FPS. No screenshot capture during measured interval."));
    O->SetStringField(TEXT("core_archive_sha256"),UTF8_TO_TCHAR(PLANET_CORE_ARCHIVE_SHA256));
    O->SetNumberField(TEXT("duration_requested_s"),F.Duration);O->SetNumberField(TEXT("width"),F.Width);O->SetNumberField(TEXT("height"),F.Height);
    O->SetArrayField(TEXT("publications"),F.Publications);
    O->SetBoolField(TEXT("measure_transitions"),F.MeasureTransitions);
    O->SetBoolField(TEXT("transition_probe_pending"),Work->ProbeFuture.IsValid());
    O->SetArrayField(TEXT("transitions"),F.Transitions);
    O->SetNumberField(TEXT("transition_skipped_busy"),F.ProbeSkippedBusy);
    O->SetNumberField(TEXT("transition_skipped_view"),F.ProbeSkippedView);
    O->SetNumberField(TEXT("game_thread_submissions"),double(F.Submissions));O->SetArrayField(TEXT("views"),F.Views);
    TArray<FScaleFrameStamp> Frames;{FScopeLock Lock(&Work->Flight->Mutex);Frames=F.Frames;O->SetBoolField(TEXT("truncated"),F.Truncated);}
    O->SetNumberField(TEXT("render_callbacks"),Frames.Num());TArray<TSharedPtr<FJsonValue>> Times,Numbers;
    TArray<double> Intervals;for(int I=0;I<Frames.Num();++I){Times.Add(MakeShared<FJsonValueNumber>(Frames[I].Seconds-F.Started));Numbers.Add(MakeShared<FJsonValueNumber>(Frames[I].Frame));if(I)Intervals.Add((Frames[I].Seconds-Frames[I-1].Seconds)*1000);}
    O->SetArrayField(TEXT("render_times_s"),Times);O->SetArrayField(TEXT("frame_numbers"),Numbers);
    if(Frames.Num()>1){const double Span=Frames.Last().Seconds-Frames[0].Seconds;
        O->SetNumberField(TEXT("average_fps"),(Frames.Num()-1)/Span);O->SetNumberField(TEXT("measured_span_s"),Span);
        Intervals.Sort();O->SetNumberField(TEXT("p95_frame_ms"),Intervals[FMath::CeilToInt(0.95*Intervals.Num())-1]);
        O->SetNumberField(TEXT("p99_frame_ms"),Intervals[FMath::CeilToInt(0.99*Intervals.Num())-1]);O->SetNumberField(TEXT("max_frame_ms"),Intervals.Last());}
    return Json(O);
}
