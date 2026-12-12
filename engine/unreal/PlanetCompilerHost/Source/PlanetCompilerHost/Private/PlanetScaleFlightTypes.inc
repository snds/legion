// Render-thread completion cadence is not GPU present or display scan-out cadence.
struct FScaleFrameStamp { double Seconds; uint32 Frame; };
struct FScaleProbeView {
    planet::scale::Vec Camera;
    std::vector<planet::scale::Vec> Directions;
    double Seconds=0;uint32 Frame=0;int32 Width=0,Height=0;bool Valid=false;
};
struct FScaleProbeResult {
    FScaleProbeView View;std::vector<planet::scale::TransitionRay> Rays;
    FString Error;int32 Publication=0;double Published=0,Milliseconds=0;
};
class FScaleFlight {
public:
    FCriticalSection Mutex;
    bool Recording=false,Truncated=false;
    TArray<FScaleFrameStamp> Frames;
    TArray<TSharedPtr<FJsonValue>> Views,Publications,Transitions;
    bool MeasureTransitions=false;int32 ProbeSkippedBusy=0,ProbeSkippedView=0;
    FString State=TEXT("warming"),Route;
    double Requested=0,Started=0,Duration=20,NextRow=0,Finished=0;
    FVector StartPose,EndPose;
    int32 Width=0,Height=0;
    uint64 Submissions=0;
};
class FScaleFlightObserver final:public FSceneViewExtensionBase {
    TWeakObjectPtr<APlanetScaleGlobe> Owner;
    TWeakObjectPtr<UWorld> World;
    FViewport* Viewport;
    TSharedPtr<FScaleFlight,ESPMode::ThreadSafe> Flight;
public:
    FScaleFlightObserver(const FAutoRegister& R,APlanetScaleGlobe* A,FViewport* V,TSharedPtr<FScaleFlight,ESPMode::ThreadSafe> F)
        :FSceneViewExtensionBase(R),Owner(A),World(A->GetWorld()),Viewport(V),Flight(F){}
    void BeginRenderViewFamily(FSceneViewFamily& Family)override{
        if(!Family.EngineShowFlags.HitProxies&&Family.Views.Num()==1&&Owner.IsValid())Owner->ObserveScaleView(Family);
    }
    void PostRenderViewFamily_RenderThread(FRDGBuilder&,FSceneViewFamily& Family)override{
        if(Family.EngineShowFlags.HitProxies||Family.Views.Num()!=1)return;
        FScopeLock Lock(&Flight->Mutex);
        if(!Flight->Recording)return;
        if(Flight->Frames.Num()>=10000){Flight->Truncated=true;return;}
        if(Flight->Frames.IsEmpty()||Flight->Frames.Last().Frame!=Family.FrameNumber)
            Flight->Frames.Add({FPlatformTime::Seconds(),Family.FrameNumber});
    }
protected:
    bool IsActiveThisFrame_Internal(const FSceneViewExtensionContext& C)const override{
        return Owner.IsValid()&&World.IsValid()&&C.Viewport==Viewport&&C.GetWorld()==World.Get();
    }
};
