#include "PlanetTerrainData.h"
#include "HAL/PlatformTime.h"
#include "Dom/JsonObject.h"
#include <iomanip>
#include <locale>
#include <sstream>

namespace
{
using J = TSharedPtr<FJsonObject>;
using A = TArray<TSharedPtr<FJsonValue>>;
bool Num(const J& O,const TCHAR* K,double& V) { return O&&O->HasTypedField<EJson::Number>(K)&&O->TryGetNumberField(K,V)&&FMath::IsFinite(V); }
bool Int(const J& O,const TCHAR* K,int32& V,int32 Lo,int32 Hi) { double D; if(!Num(O,K,D)||D<Lo||D>Hi||D!=FMath::FloorToDouble(D))return false; V=int32(D); return true; }
bool Str(const J& O,const TCHAR* K,FString& V) { return O&&O->HasTypedField<EJson::String>(K)&&O->TryGetStringField(K,V); }
bool Arr(const J& O,const TCHAR* K,const A*& V,int32 Count=-1) { return O&&O->TryGetArrayField(K,V)&&V&&(Count<0||V->Num()==Count); }
bool Obj(const J& O,const TCHAR* K,J& V) { const J* P=nullptr; if(!O||!O->TryGetObjectField(K,P)||!P||!P->IsValid())return false; V=*P; return true; }
bool Val(const TSharedPtr<FJsonValue>& V,double& D) {return V&&V->Type==EJson::Number&&V->TryGetNumber(D)&&FMath::IsFinite(D);}
bool Index(const TSharedPtr<FJsonValue>& V,int32& I,int32 Lo,int32 Hi) {double D;if(!Val(V,D)||D<Lo||D>Hi||D!=FMath::FloorToDouble(D))return false;I=int32(D);return true;}
bool HashId(const FString& V) {if(V.Len()!=24||!V.StartsWith(TEXT("fnv1a64-")))return false;for(TCHAR C:V.Mid(8))if(!((C>='0'&&C<='9')||(C>='a'&&C<='f')))return false;return true;}
FString G17(double V){std::ostringstream O;O.imbue(std::locale::classic());O<<std::setprecision(17)<<(V==0?0.0:V);return UTF8_TO_TCHAR(O.str().c_str());}
double Cross(const FVector& A,const FVector& B,const FVector& C) {return (B.X-A.X)*(C.Y-A.Y)-(B.Y-A.Y)*(C.X-A.X);}
double Height(const FVector& P,const FVector& A,const FVector& B,const FVector& C)
{const double D=Cross(A,B,C); const double U=Cross(P,B,C)/D,V=Cross(A,P,C)/D;return U*A.Z+V*B.Z+(1-U-V)*C.Z;}
FString Key(int32 L,int32 X,int32 Y){return FString::Printf(TEXT("L%d-X%d-Y%d"),L,X,Y);}
FVector GridPoint(const FTerrainRequest& R,int32 I,int32 J)
{const int32 N=R.Region->Request.Resolution;return FVector(I,J,R.Region->Snapshots[R.Snapshot].GroundZ[J*(N+1)+I]);}
void AddTriangle(TArray<int32>& T,int32 A0,int32 B,int32 C){T.Append({A0,B,C});}
TArray<int32> TileTriangles(const FTerrainRequest& R,const FTerrainLeaf& L)
{
    const int32 N=R.Region->Request.Resolution,S=L.Step,Ox=L.X*L.Span,Oy=L.Y*L.Span;
    const auto Id=[&](int32 X,int32 Y){return (Oy+Y)*(N+1)+Ox+X;};
    TArray<int32> Out;
    for(int32 Y=0;Y<4;++Y)for(int32 X=0;X<4;++X)
    {
        const int32 X0=X*S,Y0=Y*S; const int32 A0=Id(X0,Y0),B=Id(X0+S,Y0),C=Id(X0,Y0+S),D=Id(X0+S,Y0+S);
        const bool South=Y==0&&(L.Mask&1),East=X==3&&(L.Mask&2),North=Y==3&&(L.Mask&4),West=X==0&&(L.Mask&8);
        if(!(South||East||North||West)){AddTriangle(Out,A0,B,D);AddTriangle(Out,A0,D,C);continue;}
        TArray<int32> P{A0};if(South)P.Add(Id(X0+S/2,Y0));P.Add(B);if(East)P.Add(Id(X0+S,Y0+S/2));P.Add(D);if(North)P.Add(Id(X0+S/2,Y0+S));P.Add(C);if(West)P.Add(Id(X0,Y0+S/2));
        const int32 Center=Id(X0+S/2,Y0+S/2);
        for(int32 K=0;K<P.Num();++K)AddTriangle(Out,Center,P[K],P[(K+1)%P.Num()]);
    }
    return Out;
}
bool Adjacent(const FTerrainLeaf& A0,const FTerrainLeaf& B,int32& Edge)
{
    const int32 Ax=A0.X*A0.Span,Ay=A0.Y*A0.Span,Bx=B.X*B.Span,By=B.Y*B.Span;
    const bool XOverlap=FMath::Max(Ax,Bx)<FMath::Min(Ax+A0.Span,Bx+B.Span),YOverlap=FMath::Max(Ay,By)<FMath::Min(Ay+A0.Span,By+B.Span);
    if(XOverlap&&Ay==By+B.Span){Edge=1;return true;}if(YOverlap&&Ax+A0.Span==Bx){Edge=2;return true;}
    if(XOverlap&&Ay+A0.Span==By){Edge=4;return true;}if(YOverlap&&Ax==Bx+B.Span){Edge=8;return true;}return false;
}
double TileError(const FTerrainRequest& R,const FTerrainLeaf& L,TFunctionRef<bool()> Interrupted)
{
    const int32 N=R.Region->Request.Resolution;const auto T=TileTriangles(R,L);double Error=0;
    for(int32 I=0;I<T.Num();I+=3)
    {
        if(Interrupted())return MAX_dbl;TArray<FVector> E;for(int32 K=0;K<3;++K)E.Add(GridPoint(R,T[I+K]%(N+1),T[I+K]/(N+1)));
        const int32 MinX=FMath::Max(0,int32(FMath::FloorToDouble(FMath::Min3(E[0].X,E[1].X,E[2].X)))),MaxX=FMath::Min(N-1,int32(FMath::CeilToDouble(FMath::Max3(E[0].X,E[1].X,E[2].X)))-1);
        const int32 MinY=FMath::Max(0,int32(FMath::FloorToDouble(FMath::Min3(E[0].Y,E[1].Y,E[2].Y)))),MaxY=FMath::Min(N-1,int32(FMath::CeilToDouble(FMath::Max3(E[0].Y,E[1].Y,E[2].Y)))-1);
        for(int32 Y=MinY;Y<=MaxY;++Y)for(int32 X=MinX;X<=MaxX;++X){const FVector A0=GridPoint(R,X,Y),B=GridPoint(R,X+1,Y),C=GridPoint(R,X,Y+1),D=GridPoint(R,X+1,Y+1);Error=FMath::Max(Error,TerrainOverlayError(E,{A0,B,D}));Error=FMath::Max(Error,TerrainOverlayError(E,{A0,D,C}));}
    }
    return Error;
}
}

FString TerrainHash(const FString& Text)
{uint64 H=14695981039346656037ull;FTCHARToUTF8 B(*Text);for(int32 I=0;I<B.Length();++I){H^=uint8(B.Get()[I]);H*=1099511628211ull;}return FString::Printf(TEXT("fnv1a64-%016llx"),H);}
FString TerrainSourceText(const FTerrainRequest& R)
{
    const auto& S=R.Region->Snapshots[R.Snapshot];
    FString T=FString::Printf(TEXT("planet-terrain-source-v1\n%s\n%d %s %d %s\n"),*R.Region->RecipeId,R.Snapshot,*G17(S.Years),R.Region->Request.Resolution,*G17(R.Region->Request.WidthM));
    for(double Z:S.GroundZ)T+=G17(Z)+TEXT("\n");
    return T;
}

bool TerrainSourceQuery(const FTerrainRequest& R,double X,double Y,FVector& P,FVector& Normal,int32& Triangle)
{
    const double W=R.Region->Request.WidthM;const int32 N=R.Region->Request.Resolution;
    if(!FMath::IsFinite(X)||!FMath::IsFinite(Y)||FMath::Abs(X)>W*.5||FMath::Abs(Y)>W*.5)return false;
    const FVector G((X/W+.5)*N,(Y/W+.5)*N,0);
    // Only neighboring cells can own a grid-edge query; iterate their canonical IDs.
    const int32 MinX=FMath::Max(0,int32(FMath::FloorToDouble(G.X))-1),MaxX=FMath::Min(N-1,int32(FMath::FloorToDouble(G.X)));
    const int32 MinY=FMath::Max(0,int32(FMath::FloorToDouble(G.Y))-1),MaxY=FMath::Min(N-1,int32(FMath::FloorToDouble(G.Y)));
    for(int32 J=MinY;J<=MaxY;++J)for(int32 I=MinX;I<=MaxX;++I)for(int32 K=0;K<2;++K)
    {
        FVector A0=GridPoint(R,I,J),B=GridPoint(R,I+1,K?J+1:J),C=GridPoint(R,K?I:I+1,J+1);
        const double Den=Cross(A0,B,C),U=Cross(G,B,C)/Den,V=Cross(A0,G,C)/Den;
        if(U< -1e-10||V< -1e-10||1-U-V< -1e-10)continue;
        P=FVector(X,Y,U*A0.Z+V*B.Z+(1-U-V)*C.Z);A0.X*=W/N;A0.Y*=W/N;B.X*=W/N;B.Y*=W/N;C.X*=W/N;C.Y*=W/N;
        Normal=FVector::CrossProduct(B-A0,C-A0).GetSafeNormal();Triangle=2*(J*N+I)+K;return true;
    }
    return false;
}

double TerrainOverlayError(const TArray<FVector>& Emitted,const TArray<FVector>& Source)
{
    if(Emitted.Num()!=3||Source.Num()!=3)return MAX_dbl;
    TArray<FVector> P=Emitted;
    for(int32 E=0;E<3&&!P.IsEmpty();++E)
    {
        TArray<FVector> Q;const FVector A0=Source[E],B=Source[(E+1)%3];
        for(int32 I=0;I<P.Num();++I)
        {
            const FVector V=P[I],W=P[(I+1)%P.Num()];const double Cv=Cross(A0,B,V),Cw=Cross(A0,B,W);const bool Vi=Cv>=-1e-12,Wi=Cw>=-1e-12;
            if(Vi)Q.Add(V);if(Vi!=Wi&&FMath::Abs(Cv-Cw)>1e-20)Q.Add(V+(W-V)*(Cv/(Cv-Cw)));
        }
        P=MoveTemp(Q);
    }
    double Error=0;for(const FVector& V:P)Error=FMath::Max(Error,FMath::Abs(Height(V,Emitted[0],Emitted[1],Emitted[2])-Height(V,Source[0],Source[1],Source[2])));
    return Error;
}

bool PrepareTerrain(const J& D,const FTerrainRequest& R,TSharedPtr<const FTerrainData,ESPMode::ThreadSafe>& Result,FString& Error,const std::atomic<bool>* Cancel,double Deadline)
{
    Result.Reset();Error=TEXT("Terrain JSON violates the frozen source, topology, or error contract.");const double Began=FPlatformTime::Seconds();
    const auto Interrupted=[&](){return (Cancel&&Cancel->load())||(Deadline>0&&FPlatformTime::Seconds()>Deadline);};
    if(!R.Region||!R.Region->Snapshots.IsValidIndex(R.Snapshot)||Interrupted()||!TArray<FString>{TEXT("coarse"),TEXT("mixed"),TEXT("finest"),TEXT("error"),TEXT("partition")}.Contains(R.Selection))return false;
    auto Out=MakeShared<FTerrainData,ESPMode::ThreadSafe>();Out->Request=R;
    FString S;J Source,Request;const A *Heights,*Hierarchy,*Vertices,*Triangles,*Tiles,*Leaves;
    const int32 N=R.Region->Request.Resolution,NodeCount=(N+1)*(N+1);const double Width=R.Region->Request.WidthM;
    int32 Resolution,Snapshot,MaxLevel=0;while((4<<MaxLevel)<N)++MaxLevel;
    double W,Years;
    if(!Str(D,TEXT("schema_version"),S)||S!=TEXT("planet-terrain-v1")||!Str(D,TEXT("topology_version"),S)||S!=TEXT("regional-quadtree-stitch-v1")||!Str(D,TEXT("core_version"),S)||S.IsEmpty()
       ||!Str(D,TEXT("scope"),S)||S!=TEXT("bounded regional source approximation; no added physical detail")||!Str(D,TEXT("source_id"),Out->SourceId)||!HashId(Out->SourceId)||!Str(D,TEXT("revision_id"),Out->RevisionId)||!HashId(Out->RevisionId)
       ||!Obj(D,TEXT("source"),Source)||!Obj(D,TEXT("request"),Request)||!Str(Source,TEXT("region_recipe_id"),S)||S!=R.Region->RecipeId
       ||!Int(Source,TEXT("snapshot_index"),Snapshot,0,32)||Snapshot!=R.Snapshot||!Int(Source,TEXT("resolution"),Resolution,16,64)||Resolution!=N||!Num(Source,TEXT("width_m"),W)||W!=Width
       ||!Num(Source,TEXT("time_years"),Years)||Years!=R.Region->Snapshots[R.Snapshot].Years||!Arr(Source,TEXT("ground_z_m"),Heights,NodeCount)
       ||!Int(D,TEXT("max_level"),Out->MaxLevel,2,4)||Out->MaxLevel!=MaxLevel||!Num(D,TEXT("error_margin_m"),Out->ErrorMarginM)||!Num(D,TEXT("max_error_m"),Out->MaxErrorM)||Out->MaxErrorM<0||Out->MaxErrorM>40001)return false;
    if(!Str(Request,TEXT("selection"),S)||S!=R.Selection||Out->SourceId!=TerrainHash(TerrainSourceText(R)))return false;
    FString Identity=Out->SourceId+TEXT("\nregional-quadtree-stitch-v1\n")+R.Selection+TEXT("\n")+G17(R.MaxErrorM)+TEXT("\n")+G17(R.PinEastM)+TEXT("\n")+G17(R.PinNorthM)+TEXT("\n")+G17(R.PinRadiusM)+TEXT("\n");
    if(R.Selection==TEXT("partition"))
    {
        if(R.MaxErrorM!=0||R.PinEastM!=0||R.PinNorthM!=0||R.PinRadiusM!=0||R.LeafKeys.IsEmpty()||R.LeafKeys.Num()>256)return false;
        const A* Keys;if(!Arr(Request,TEXT("leaf_keys"),Keys,R.LeafKeys.Num()))return false;
        Identity=Out->SourceId+TEXT("\nregional-quadtree-stitch-v1\nregional-partition-v1\n");
        for(int32 I=0;I<R.LeafKeys.Num();++I){FString K;if(!(*Keys)[I]->TryGetString(K)||K!=R.LeafKeys[I])return false;Identity+=K+TEXT("\n");}
    }
    else if(!R.LeafKeys.IsEmpty()||Request->HasField(TEXT("leaf_keys")))return false;
    if(Out->RevisionId!=TerrainHash(Identity))return false;
    for(const auto& Pair:TArray<TPair<const TCHAR*,double>>{{TEXT("max_error_m"),R.MaxErrorM},{TEXT("pin_east_m"),R.PinEastM},{TEXT("pin_north_m"),R.PinNorthM},{TEXT("pin_radius_m"),R.PinRadiusM}})
    {double V;if(!Num(Request,Pair.Key,V)||V!=Pair.Value)return false;}
    double AbsMax=0;Out->MinimumM=MAX_dbl;Out->MaximumM=-MAX_dbl;
    for(int32 I=0;I<NodeCount;++I){double Z;if(!Val((*Heights)[I],Z)||Z!=R.Region->Snapshots[R.Snapshot].GroundZ[I]||FMath::Abs(Z)>20000)return false;AbsMax=FMath::Max(AbsMax,FMath::Abs(Z));Out->MinimumM=FMath::Min(Out->MinimumM,Z);Out->MaximumM=FMath::Max(Out->MaximumM,Z);}
    const double Margin=1e-8+1e-12*AbsMax;if(FMath::Abs(Out->ErrorMarginM-Margin)>1e-15)return false;
    int32 HierarchyCount=0;for(int32 L=0;L<=MaxLevel;++L)HierarchyCount+=1<<(2*L);
    if(!Arr(D,TEXT("hierarchy"),Hierarchy,HierarchyCount)||!Arr(D,TEXT("vertices"),Vertices)||Vertices->Num()<25||Vertices->Num()>NodeCount||!Arr(D,TEXT("triangles"),Triangles)||Triangles->Num()<32||Triangles->Num()>N*N*4
       ||!Arr(D,TEXT("triangle_tiles"),Tiles,Triangles->Num())||!Arr(D,TEXT("leaves"),Leaves)||Leaves->Num()<1||Leaves->Num()>(N/4)*(N/4))return false;
    TMap<FString,J> Records;TMap<FString,TArray<double>> VerifiedErrors;int32 H=0;
    for(int32 L=0;L<=MaxLevel;++L)for(int32 Y=0;Y<(1<<L);++Y)for(int32 X=0;X<(1<<L);++X)
    {
        if(Interrupted())return false;J O=(*Hierarchy)[H++]->AsObject();int32 Lv,Xv,Yv,Span,Step;FString K,Parent;const A *Ids,*Residuals,*Errors;double Max;
        if(!Str(O,TEXT("key"),K)||K!=Key(L,X,Y)||!Int(O,TEXT("level"),Lv,0,4)||Lv!=L||!Int(O,TEXT("x"),Xv,0,15)||Xv!=X||!Int(O,TEXT("y"),Yv,0,15)||Yv!=Y||!Int(O,TEXT("span"),Span,4,64)||Span!=(N>>L)||!Int(O,TEXT("step"),Step,1,16)||Step!=Span/4
           ||!Str(O,TEXT("parent_key"),Parent)||Parent!=(L?Key(L-1,X/2,Y/2):TEXT(""))||!Arr(O,TEXT("node_ids"),Ids,25)||!Arr(O,TEXT("parent_residual_m"),Residuals,25)||!Arr(O,TEXT("mask_error_m"),Errors,16)||!Num(O,TEXT("max_error_m"),Max)||Max<0||Max>40001)return false;
        double Highest=0;for(int32 I=0;I<16;++I){double E;if(!Val((*Errors)[I],E)||E<0||E>40001||(L==MaxLevel&&E!=0))return false;Highest=FMath::Max(Highest,E);}if(Highest!=Max)return false;
        for(int32 Jj=0;Jj<5;++Jj)for(int32 Ii=0;Ii<5;++Ii)
        {
            const int32 I=Jj*5+Ii,Gx=X*Span+Ii*Step,Gy=Y*Span+Jj*Step;int32 Id;double Residual;
            if(!Index((*Ids)[I],Id,0,NodeCount-1)||Id!=Gy*(N+1)+Gx||!Val((*Residuals)[I],Residual))return false;
            double Expected=0;if(L){const int32 Ps=2*Step,Pox=(X/2)*Span*2,Poy=(Y/2)*Span*2,Px=Pox+FMath::Min(3,(Gx-Pox)/Ps)*Ps,Py=Poy+FMath::Min(3,(Gy-Poy)/Ps)*Ps;const FVector P=GridPoint(R,Gx,Gy),A0=GridPoint(R,Px,Py),B=GridPoint(R,Px+Ps,Py),C=GridPoint(R,Px,Py+Ps),Dd=GridPoint(R,Px+Ps,Py+Ps);Expected=P.Z-((Gx-Px>=Gy-Py)?Height(P,A0,B,Dd):Height(P,A0,Dd,C));}
            if(FMath::Abs(Residual-Expected)>Margin*2)return false;
        }
        TArray<double> ActualErrors;for(int32 Mask=0;Mask<16;++Mask)
        {
            FTerrainLeaf Tile;Tile.Level=L;Tile.X=X;Tile.Y=Y;Tile.Span=Span;Tile.Step=Step;Tile.Mask=Mask;
            const double Actual=L==MaxLevel?0:TileError(R,Tile,Interrupted);double Reported;
            if(Interrupted()||!Val((*Errors)[Mask],Reported)||Actual>Reported+Margin*.1||Reported>Actual+Margin*2)return false;
            ActualErrors.Add(Actual);
        }
        VerifiedErrors.Add(K,MoveTemp(ActualErrors));Records.Add(K,O);
    }
    TArray<FTerrainLeaf> ExpectedSelection;
    TFunction<void(int32,int32,int32)> Select=[&](int32 L,int32 X,int32 Y)
    {
        FTerrainLeaf Tile;Tile.Level=L;Tile.X=X;Tile.Y=Y;Tile.Span=N>>L;Tile.Step=Tile.Span/4;Tile.Key=Key(L,X,Y);
        bool Split=R.Selection==TEXT("finest")||(R.Selection==TEXT("mixed")&&X==0&&Y==0);
        if(R.Selection==TEXT("error"))Split=Records[Tile.Key]->GetNumberField(TEXT("max_error_m"))>R.MaxErrorM;
        if(R.PinRadiusM>0){const double MinX=(double(X*Tile.Span)/N-.5)*Width,MinY=(double(Y*Tile.Span)/N-.5)*Width,Extent=double(Tile.Span)*Width/N;const double Dx=R.PinEastM-FMath::Clamp(R.PinEastM,MinX,MinX+Extent),Dy=R.PinNorthM-FMath::Clamp(R.PinNorthM,MinY,MinY+Extent);Split|=Dx*Dx+Dy*Dy<=R.PinRadiusM*R.PinRadiusM;}
        if(Split&&L<MaxLevel){for(int32 Dy=0;Dy<2;++Dy)for(int32 Dx=0;Dx<2;++Dx)Select(L+1,X*2+Dx,Y*2+Dy);}else ExpectedSelection.Add(Tile);
    };
    if(R.Selection==TEXT("partition"))
    {
        for(const FString& K:R.LeafKeys)
        {
            const J* Record=Records.Find(K);if(!Record)return false;
            FTerrainLeaf Tile;Tile.Key=K;Tile.Level=int32((*Record)->GetNumberField(TEXT("level")));Tile.X=int32((*Record)->GetNumberField(TEXT("x")));Tile.Y=int32((*Record)->GetNumberField(TEXT("y")));Tile.Span=N>>Tile.Level;Tile.Step=Tile.Span/4;ExpectedSelection.Add(Tile);
        }
    }
    else Select(0,0,0);
    for(bool Changed=R.Selection!=TEXT("partition");Changed;)
    {
        Changed=false;for(int32 I=0;I<ExpectedSelection.Num()&&!Changed;++I)for(int32 Jj=I+1;Jj<ExpectedSelection.Num();++Jj)
        {int32 Edge;if(Adjacent(ExpectedSelection[I],ExpectedSelection[Jj],Edge)&&FMath::Abs(ExpectedSelection[I].Level-ExpectedSelection[Jj].Level)>1){const int32 Coarse=ExpectedSelection[I].Level<ExpectedSelection[Jj].Level?I:Jj;const auto Tile=ExpectedSelection[Coarse];ExpectedSelection.RemoveAt(Coarse);for(int32 Dy=0;Dy<2;++Dy)for(int32 Dx=0;Dx<2;++Dx)Select(Tile.Level+1,Tile.X*2+Dx,Tile.Y*2+Dy);Changed=true;break;}}
    }
    ExpectedSelection.Sort([](const auto& A0,const auto& B){return A0.Level!=B.Level?A0.Level<B.Level:A0.Y!=B.Y?A0.Y<B.Y:A0.X<B.X;});
    if(ExpectedSelection.Num()!=Leaves->Num())return false;
    if(R.Selection==TEXT("partition"))for(int32 I=0;I<ExpectedSelection.Num();++I)if(ExpectedSelection[I].Key!=R.LeafKeys[I])return false;
    TArray<uint8> Covered;Covered.Init(0,N*N);int32 Next=0;int32 LastOrder=-1;
    for(int32 I=0;I<Leaves->Num();++I)
    {
        J O=(*Leaves)[I]->AsObject();FTerrainLeaf L;
        if(!Str(O,TEXT("key"),L.Key)||!Records.Contains(L.Key)||!Int(O,TEXT("level"),L.Level,0,MaxLevel)||!Int(O,TEXT("x"),L.X,0,(1<<L.Level)-1)||!Int(O,TEXT("y"),L.Y,0,(1<<L.Level)-1)||L.Key!=Key(L.Level,L.X,L.Y)
           ||!Int(O,TEXT("span"),L.Span,4,64)||L.Span!=(N>>L.Level)||!Int(O,TEXT("step"),L.Step,1,16)||L.Step!=L.Span/4||!Int(O,TEXT("edge_mask"),L.Mask,0,15)||(L.Level==MaxLevel&&L.Mask)
           ||!Int(O,TEXT("first_triangle"),L.First,0,Triangles->Num())||L.First!=Next||!Int(O,TEXT("triangle_count"),L.Count,32,128)||L.Count>Triangles->Num()-Next||!Num(O,TEXT("error_m"),L.ErrorM)||L.ErrorM<0||L.ErrorM>40001)return false;
        const int32 Order=L.Level*256+L.Y*16+L.X;if(Order<=LastOrder||L.Key!=ExpectedSelection[I].Key)return false;LastOrder=Order;Next+=L.Count;
        const int32 Ox=L.X*L.Span,Oy=L.Y*L.Span;for(int32 Y=Oy;Y<Oy+L.Span;++Y)for(int32 X=Ox;X<Ox+L.Span;++X)if(Covered[Y*N+X]++)return false;
        if(R.PinRadiusM>0){const double MinX=(double(Ox)/N-.5)*Width,MinY=(double(Oy)/N-.5)*Width,Extent=double(L.Span)*Width/N;const double Dx=R.PinEastM-FMath::Clamp(R.PinEastM,MinX,MinX+Extent),Dy=R.PinNorthM-FMath::Clamp(R.PinNorthM,MinY,MinY+Extent);if(Dx*Dx+Dy*Dy<=R.PinRadiusM*R.PinRadiusM&&L.Level!=MaxLevel)return false;}
        Out->Leaves.Add(L);
    }
    if(Next!=Triangles->Num())return false;for(uint8 C:Covered)if(C!=1)return false;
    for(const auto& L:Out->Leaves){int32 Mask=0;for(const auto& B:Out->Leaves){int32 Edge;if(Adjacent(L,B,Edge)){if(FMath::Abs(L.Level-B.Level)>1)return false;if(B.Level>L.Level)Mask|=Edge;}}if(Mask!=L.Mask)return false;}
    TMap<int32,int32> VertexByNode;int32 Previous=-1;
    for(int32 I=0;I<Vertices->Num();++I)
    {
        J O=(*Vertices)[I]->AsObject();int32 Id,X,Y;const A *Grid,*Position;double Px,Py,Pz;
        if(!Int(O,TEXT("node_id"),Id,0,NodeCount-1)||Id<=Previous||!Arr(O,TEXT("grid"),Grid,2)||!Index((*Grid)[0],X,0,N)||!Index((*Grid)[1],Y,0,N)||Id!=Y*(N+1)+X||!Arr(O,TEXT("position_m"),Position,3)||!Val((*Position)[0],Px)||!Val((*Position)[1],Py)||!Val((*Position)[2],Pz)
          ||FMath::Abs(Px-(double(X)/N-.5)*Width)>1e-8||FMath::Abs(Py-(double(Y)/N-.5)*Width)>1e-8||Pz!=R.Region->Snapshots[R.Snapshot].GroundZ[Id])return false;
        Previous=Id;VertexByNode.Add(Id,I);Out->NodeIds.Add(Id);
        // The single quantization is shared by rendering, CPU queries and Chaos.
        Out->Vertices.Add(FVector(FVector3f(Px*100,-Py*100,Pz*100)));Out->Normals.Add(FVector::ZeroVector);
    }
    TArray<bool> Used;Used.Init(false,Vertices->Num());double SelectedError=0;int32 TriIndex=0;
    for(int32 Li=0;Li<Out->Leaves.Num();++Li)
    {
        const auto& L=Out->Leaves[Li];const auto Expected=TileTriangles(R,L);if(Expected.Num()!=L.Count*3)return false;const double ActualError=VerifiedErrors[L.Key][L.Mask];
        for(int32 Ti=0;Ti<L.Count;++Ti,++TriIndex)
        {
            if(Interrupted())return false;int32 Owner;if(!Index((*Tiles)[TriIndex],Owner,0,Out->Leaves.Num()-1)||Owner!=Li)return false;
            const A* T=nullptr;if(!(*Triangles)[TriIndex]->TryGetArray(T)||!T||T->Num()!=3)return false;TArray<FVector> E;
            for(int32 K=0;K<3;++K){int32 V;if(!Index((*T)[K],V,0,Vertices->Num()-1)||Out->NodeIds[V]!=Expected[Ti*3+K])return false;Out->Triangles.Add(V);Used[V]=true;const int32 Id=Out->NodeIds[V];E.Add(GridPoint(R,Id%(N+1),Id/(N+1)));}
            if(Cross(E[0],E[1],E[2])<=0)return false;Out->TriangleLeaves.Add(Li);
            const int32 Base=Out->Triangles.Num()-3;const FVector Normal=-FVector::CrossProduct(Out->Vertices[Out->Triangles[Base+1]]-Out->Vertices[Out->Triangles[Base]],Out->Vertices[Out->Triangles[Base+2]]-Out->Vertices[Out->Triangles[Base]]).GetSafeNormal();for(int32 K=0;K<3;++K)Out->Normals[Out->Triangles[Base+K]]+=Normal;
        }
        const A* MaskErrors;double Bound;if(!Arr(Records[L.Key],TEXT("mask_error_m"),MaskErrors,16)||!Val((*MaskErrors)[L.Mask],Bound)||Bound!=L.ErrorM||ActualError>L.ErrorM+Margin*.1||L.ErrorM>ActualError+Margin*2)return false;
        if(R.Selection==TEXT("error")&&L.ErrorM>R.MaxErrorM+Margin)return false;SelectedError=FMath::Max(SelectedError,L.ErrorM);
    }
    for(bool U:Used)if(!U)return false;if(SelectedError!=Out->MaxErrorM)return false;
    for(FVector& V:Out->Normals)V.Normalize();
    for(int32 I=0;I<Out->Vertices.Num();++I)
    {
        const double Z=Out->Vertices[I].Z/100,Alpha=(Z-Out->MinimumM)/FMath::Max(1e-9,Out->MaximumM-Out->MinimumM);
        Out->Colors[0].Add(FLinearColor::LerpUsingHSV(FLinearColor(.10f,.24f,.32f),FLinearColor(.87f,.77f,.53f),Alpha));
        Out->Colors[1].Add(FLinearColor(.4f,.4f,.4f));Out->Colors[2].Add(FLinearColor(.1f,.4f,.3f));
    }
    for(int32 Ti=0;Ti<Out->TriangleLeaves.Num();++Ti){const auto& L=Out->Leaves[Out->TriangleLeaves[Ti]];const float Detail=float(L.Level)/MaxLevel,ErrorScale=float(L.ErrorM/FMath::Max(1e-9,Out->MaxErrorM));for(int32 K=0;K<3;++K){const int32 V=Out->Triangles[Ti*3+K];Out->Colors[1][V]=FLinearColor(.15f+.6f*Detail,.35f,.75f-.5f*Detail);Out->Colors[2][V]=FLinearColor(.15f+.75f*ErrorScale,.65f-.5f*ErrorScale,.3f);}}
    Out->PrepareMilliseconds=(FPlatformTime::Seconds()-Began)*1000;Result=Out;Error.Reset();return true;
}
