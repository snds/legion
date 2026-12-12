// One pinned published mesh and one off-thread radial query per globe.
FString APlanetScaleGlobe::StartSurfaceQuery(double Latitude,double Longitude,double TiltDegrees){
    if(!FMath::IsFinite(TiltDegrees)||FMath::Abs(TiltDegrees)>180||!FMath::IsFinite(Latitude)||!FMath::IsFinite(Longitude)||Latitude< -90||Latitude>90||Longitude< -180||Longitude>180)
        return TEXT("{\"error\":\"Finite latitude [-90,90], longitude [-180,180], tilt [-180,180] required\"}");
    if(!Work||!Work->Committed)return TEXT("{\"error\":\"No committed surface\"}");
    if(Work->QueryFuture.IsValid()&&!Work->QueryFuture.IsReady())return TEXT("{\"error\":\"Surface query already running\"}");
    // Consume an older completed future before replacing its one retained result.
    if(Work->QueryFuture.IsValid())Work->QueryFuture.Get();
    Work->QueryResult.Reset();Work->QueryID=FGuid::NewGuid().ToString();Work->QueryPublication=PublishedRevisions;Work->QueryTilt=TiltDegrees;
    const auto Mesh=Work->Committed;
    const auto Origin=planet::scale::position(Latitude,Longitude,20000);
    const auto Up=planet::scale::unit(Origin);
    const FVector N(Up.x,Up.y,Up.z);
    const FVector T=FVector::CrossProduct(N,FMath::Abs(N.Z)<0.9?FVector::UpVector:FVector::RightVector).GetSafeNormal();
    const double Angle=FMath::DegreesToRadians(TiltDegrees);
    const auto Direction=Up*(-FMath::Cos(Angle))+planet::scale::Vec{T.X,T.Y,T.Z}*FMath::Sin(Angle);
    Work->QueryFuture=Async(EAsyncExecution::ThreadPool,[Mesh,Origin,Direction]{
        FScaleQueryResult R;R.Origin=Origin;R.Direction=Direction;const double Started=FPlatformTime::Seconds();
        try{R.Hit=planet::scale::query_surface(*Mesh,Origin,{Direction},100000).at(0);}
        catch(const std::exception& E){R.Error=UTF8_TO_TCHAR(E.what());}
        R.WorkerMs=(FPlatformTime::Seconds()-Started)*1000;return R;
    });
    return SurfaceQueryResult();
}
FString APlanetScaleGlobe::SurfaceQueryResult(){
    if(!Work||Work->QueryID.IsEmpty())return TEXT("{\"state\":\"absent\"}");
    if(Work->QueryFuture.IsValid()&&Work->QueryFuture.IsReady())Work->QueryResult=Work->QueryFuture.Get();
    auto O=MakeShared<FJsonObject>();
    O->SetStringField(TEXT("query_id"),Work->QueryID);
    O->SetNumberField(TEXT("tilt_degrees"),Work->QueryTilt);
    O->SetNumberField(TEXT("publication"),Work->QueryPublication);
    O->SetNumberField(TEXT("current_publication"),PublishedRevisions);
    O->SetBoolField(TEXT("stale"),Work->QueryPublication!=PublishedRevisions);
    O->SetStringField(TEXT("core_archive_sha256"),UTF8_TO_TCHAR(PLANET_CORE_ARCHIVE_SHA256));
    O->SetStringField(TEXT("scope"),TEXT("Committed uploaded surface; ray starts +20 km, length 100 km, tilt from inward radial. Geometry query; current results include a matching query-only native physics trace."));
    if(!Work->QueryResult.IsSet()){O->SetStringField(TEXT("state"),TEXT("running"));return Json(O);}
    const auto& R=Work->QueryResult.GetValue();
    O->SetStringField(TEXT("state"),R.Error.IsEmpty()?TEXT("completed"):TEXT("failed"));
    if(!R.Error.IsEmpty())O->SetStringField(TEXT("error"),R.Error);
    O->SetNumberField(TEXT("worker_ms"),R.WorkerMs);
    auto Vector=[](planet::scale::Vec P){TArray<TSharedPtr<FJsonValue>> A;for(double X:{P.x,P.y,P.z})A.Add(MakeShared<FJsonValueNumber>(X));return A;};
    O->SetArrayField(TEXT("origin_m"),Vector(R.Origin));O->SetArrayField(TEXT("direction"),Vector(R.Direction));
    O->SetBoolField(TEXT("hit"),R.Hit.hit);
    if(R.Hit.hit){
        O->SetNumberField(TEXT("distance_m"),R.Hit.distance_m);
        const auto Position=R.Origin+R.Direction*R.Hit.distance_m;
        O->SetArrayField(TEXT("position_m"),Vector(Position));
        O->SetNumberField(TEXT("height_above_reference_m"),planet::scale::length(Position)-planet::scale::radius_m);
        TArray<TSharedPtr<FJsonValue>> Triangle;for(auto P:R.Hit.triangle_m)Triangle.Add(MakeShared<FJsonValueArray>(Vector(P)));
        O->SetArrayField(TEXT("triangle_m"),Triangle);
    }else O->SetField(TEXT("distance_m"),MakeShared<FJsonValueNull>());
    if(Work->QueryPublication==PublishedRevisions){
        const double TraceStarted=FPlatformTime::Seconds();FHitResult Best;bool Found=false;double Closest=10000000;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(PlanetSurfaceQuery),true);
        const FVector Start=Native(R.Origin),End=Native(R.Origin+R.Direction*100000);
        for(auto C:Active){FHitResult Hit;
            if(C->LineTraceComponent(Hit,Start,End,Params)&&Hit.Distance<Closest){Best=Hit;Closest=Hit.Distance;Found=true;}}
        FHitResult WorldHit;for(auto A:Work->Hidden)if(A.IsValid())Params.AddIgnoredActor(A.Get());
        const bool WorldFound=GetWorld()->LineTraceSingleByChannel(WorldHit,Start,End,ECC_Visibility,Params);
        O->SetBoolField(TEXT("physics_world_hit"),WorldFound);
        O->SetBoolField(TEXT("physics_world_owned"),WorldFound&&WorldHit.GetActor()==this);
        if(WorldFound)O->SetArrayField(TEXT("physics_world_position_m"),Vector(Source(WorldHit.ImpactPoint)));
        O->SetBoolField(TEXT("physics_hit"),Found);
        O->SetNumberField(TEXT("physics_trace_ms"),(FPlatformTime::Seconds()-TraceStarted)*1000);
        if(Found){O->SetNumberField(TEXT("physics_distance_m"),Best.Distance/100);
            O->SetArrayField(TEXT("physics_position_m"),Vector(Source(Best.ImpactPoint)));
            O->SetArrayField(TEXT("physics_normal"),Vector({Best.ImpactNormal.X,Best.ImpactNormal.Y,Best.ImpactNormal.Z}));}
    }
    return Json(O);
}
