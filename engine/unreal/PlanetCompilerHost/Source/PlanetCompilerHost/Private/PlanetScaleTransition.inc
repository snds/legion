void APlanetScaleGlobe::QueueTransitionProbe(){
    if(!Work->Flight||!Work->Flight->MeasureTransitions||Work->Flight->State!=TEXT("running"))return;
    if(Work->ProbeFuture.IsValid()){++Work->Flight->ProbeSkippedBusy;return;}
    const double Published=FPlatformTime::Seconds();
    if(!Work->Committed||!Work->ProbeView.Valid||Published-Work->ProbeView.Seconds>0.25){++Work->Flight->ProbeSkippedView;return;}
    const auto Before=Work->Committed,After=Work->Upload;const auto View=Work->ProbeView;const int32 Publication=PublishedRevisions;
    Work->ProbeFuture=Async(EAsyncExecution::ThreadPool,[Before,After,View,Publication,Published](){
        FScaleProbeResult R;R.View=View;R.Publication=Publication;R.Published=Published;const double Started=FPlatformTime::Seconds();
        try{R.Rays=planet::scale::probe_transition(*Before,*After,View.Camera,View.Directions,planet::scale::radius_m*8);}
        catch(const std::exception& E){R.Error=UTF8_TO_TCHAR(E.what());}
        R.Milliseconds=(FPlatformTime::Seconds()-Started)*1000;return R;
    });
}
void APlanetScaleGlobe::CollectTransitionProbe(){
    if(!Work->ProbeFuture.IsValid()||!Work->ProbeFuture.IsReady())return;
    const auto R=Work->ProbeFuture.Get();Work->ProbeFuture=TFuture<FScaleProbeResult>();if(!Work->Flight)return;
    auto& F=*Work->Flight;auto O=MakeShared<FJsonObject>();
    O->SetNumberField(TEXT("publication"),R.Publication);O->SetNumberField(TEXT("previous_publication"),R.Publication-1);
    O->SetNumberField(TEXT("view_frame"),R.View.Frame);O->SetNumberField(TEXT("view_seconds"),R.View.Seconds-F.Started);
    O->SetNumberField(TEXT("publication_seconds"),R.Published-F.Started);O->SetNumberField(TEXT("view_age_ms"),(R.Published-R.View.Seconds)*1000);
    O->SetNumberField(TEXT("probe_ms"),R.Milliseconds);O->SetNumberField(TEXT("width"),R.View.Width);O->SetNumberField(TEXT("height"),R.View.Height);
    auto Vector=[](planet::scale::Vec P){TArray<TSharedPtr<FJsonValue>> A;A.Add(MakeShared<FJsonValueNumber>(P.x));A.Add(MakeShared<FJsonValueNumber>(P.y));A.Add(MakeShared<FJsonValueNumber>(P.z));return A;};
    O->SetArrayField(TEXT("camera_m"),Vector(R.View.Camera));
    if(!R.Error.IsEmpty()){O->SetStringField(TEXT("error"),R.Error);F.Transitions.Add(MakeShared<FJsonValueObject>(O));return;}
    TArray<TSharedPtr<FJsonValue>> Rays;double Max=0;int32 Witness=-1,Pairs=0,Changes=0;
    for(int32 I=0;I<int32(R.Rays.size());++I){
        const auto& S=R.Rays[I];auto Q=MakeShared<FJsonObject>();Q->SetArrayField(TEXT("direction"),Vector(R.View.Directions[I]));
        Q->SetNumberField(TEXT("ndc_x"),-0.9+(I%9)*0.225);Q->SetNumberField(TEXT("ndc_y"),-0.9+(I/9)*0.45);
        if(S.before.hit)Q->SetNumberField(TEXT("before_m"),S.before.distance_m);else Q->SetField(TEXT("before_m"),MakeShared<FJsonValueNull>());
        if(S.after.hit)Q->SetNumberField(TEXT("after_m"),S.after.distance_m);else Q->SetField(TEXT("after_m"),MakeShared<FJsonValueNull>());
        if(S.before.hit&&S.after.hit){++Pairs;const double D=FMath::Abs(S.before.distance_m-S.after.distance_m);if(Witness<0||D>Max){Max=D;Witness=I;}}
        else if(S.before.hit!=S.after.hit)++Changes;
        Rays.Add(MakeShared<FJsonValueObject>(Q));
    }
    O->SetArrayField(TEXT("rays"),Rays);O->SetNumberField(TEXT("both_hit_count"),Pairs);O->SetNumberField(TEXT("hit_change_count"),Changes);
    O->SetNumberField(TEXT("max_sampled_displacement_m"),Max);O->SetNumberField(TEXT("witness_index"),Witness);
    if(Witness>=0){
        auto Triangle=[&Vector](const std::array<planet::scale::Vec,3>& T){TArray<TSharedPtr<FJsonValue>> A;for(auto P:T)A.Add(MakeShared<FJsonValueArray>(Vector(P)));return A;};
        O->SetArrayField(TEXT("before_triangle_m"),Triangle(R.Rays[Witness].before.triangle_m));
        O->SetArrayField(TEXT("after_triangle_m"),Triangle(R.Rays[Witness].after.triangle_m));
    }
    F.Transitions.Add(MakeShared<FJsonValueObject>(O));
}
