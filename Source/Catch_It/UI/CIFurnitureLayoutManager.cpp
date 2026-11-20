#include "UI/CIFurnitureLayoutManager.h"
#include "UI/CIFurnitureLayoutReadyComponent.h"
#include "UI/CIRandomExitPoint.h"
#include "UI/CIPushDoor.h"
#include "UI/CIVaultWindow.h"
#include "Components/BoxComponent.h"
#include "Interaction/CIFurniture.h"
#include "Interaction/CISearchFurniture.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Engine/OverlapResult.h"
#include "PhysicsEngine/BodySetup.h"
#include "Misc/Crc.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "State/CIPlayerState.h"
#include "Net/UnrealNetwork.h"
#include "HAL/PlatformTime.h"
#include "UObject/UnrealType.h"
#if WITH_EDITOR
#include "ScopedTransaction.h"
#endif

namespace CIFurnitureLayout
{
    FBox Bounds(const ACIFurnitureSpawnPoint* Point, const FTransform& Transform)
    {
        FBox Box = Point->FurnitureMesh->GetBoundingBox().TransformBy(Transform);
        // 보이는 메시보다 단순 충돌이 큰 에셋도 실제 차지하는 면적에 포함함
        if (const UBodySetup* Body = Point->FurnitureMesh->GetBodySetup(); Body && Body->AggGeom.GetElementCount() > 0)
            Box += Body->AggGeom.CalcAABB(Transform);
        return Box;
    }

    FBox FrontSpace(const ACIFurnitureSpawnPoint* Point, const FTransform& Transform)
    {
        const FBox Box = Bounds(Point, Transform);
        const FVector Front = Transform.TransformVectorNoScale(FRotator(0,Point->FrontYaw,0).Vector());
        const FVector Side(-Front.Y,Front.X,0);
        const double Depth = FMath::Abs(Front.X)*Box.GetExtent().X + FMath::Abs(Front.Y)*Box.GetExtent().Y;
        FBox Space(ForceInit);
        // 앞쪽 캡슐 검사의 반지름까지 포함해서 다른 랜덤 가구도 이 공간을 침범하지 않게 함
        for (double Along : {6.0,152.0}) for (double Across : {-45.0,45.0})
        {
            FVector P = Box.GetCenter() + Front*(Depth+Along) + Side*Across;
            P.Z = Box.Min.Z+99;
            Space += P-FVector(0,0,90);
            Space += P+FVector(0,0,90);
        }
        return Space;
    }

    double Gap2D(const FBox& A, const FBox& B)
    {
        const double X = FMath::Max(0.0, FMath::Max(A.Min.X-B.Max.X, B.Min.X-A.Max.X));
        const double Y = FMath::Max(0.0, FMath::Max(A.Min.Y-B.Max.Y, B.Min.Y-A.Max.Y));
        return FMath::Sqrt(X*X + Y*Y);
    }

    bool NarrowGap(const FBox& A, const FBox& B, double Minimum)
    {
        if (A.Max.Z <= B.Min.Z + 5.0 || B.Max.Z <= A.Min.Z + 5.0) return false;
        const double Gap = Gap2D(A, B);
        // 8cm 이하는 맞붙은 덩어리로 봄. 지나갈 듯 보이는 중간 폭의 틈만 제외함
        return Gap > 8.0 && Gap < Minimum;
    }

    void Shuffle(TArray<int32>& Indices, FRandomStream& Random)
    {
        for (int32 I = Indices.Num() - 1; I > 0; --I) Indices.Swap(I, Random.RandRange(0, I));
    }
}

ACIFurniturePassageClearance::ACIFurniturePassageClearance()
{
    bNetLoadOnClient = false;
    ClearArea = CreateDefaultSubobject<UBoxComponent>(TEXT("ClearArea"));
    ClearArea->SetupAttachment(RootComponent);
    ClearArea->SetBoxExtent(FVector(150,160,120));
    ClearArea->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ClearArea->SetGenerateOverlapEvents(false);
    ClearArea->SetHiddenInGame(true);
}

ACIFurnitureSpawnPoint::ACIFurnitureSpawnPoint()
{
    bNetLoadOnClient = false;
    SetActorEnableCollision(false);
}

FTransform ACIFurnitureSpawnPoint::GetCandidateTransform(int32 Index) const
{
    const FQuat Base = GetActorQuat();
    const FQuat Rotation = Base * FRotator(0,CandidateYawOffsets.IsValidIndex(Index) ? CandidateYawOffsets[Index] : 0,0).Quaternion();
    const FVector LocalCenter = FurnitureMesh ? FurnitureMesh->GetBoundingBox().GetCenter()*FurnitureScale : FVector::ZeroVector;
    const FVector Center = GetActorLocation()+CandidateOffsets[Index]+Base.RotateVector(LocalCenter);
    return FTransform(Rotation,Center-Rotation.RotateVector(LocalCenter),FurnitureScale);
}

ACIFurnitureLayoutManager::ACIFurnitureLayoutManager()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = 0.1f;
}

ACIFurnitureLayoutManager* ACIFurnitureLayoutManager::Find(const UWorld* World)
{
    if (World)
    {
        for (TActorIterator<ACIFurnitureLayoutManager> It(World); It; ++It) return *It;
    }
    return nullptr;
}

void ACIFurnitureLayoutManager::BeginPlay()
{
    Super::BeginPlay();
    if (HasAuthority()) GenerateLayout();
}

FTransform ACIFurnitureLayoutManager::ResolveWallPlacement(const ACIFurnitureSpawnPoint* Point,
    const FTransform& Transform, const FCollisionQueryParams& Params, bool& bWallSide) const
{
    bWallSide = false;
    const FBox Box = CIFurnitureLayout::Bounds(Point, Transform);
    const FVector Back = -Transform.TransformVectorNoScale(FRotator(0,Point->FrontYaw,0).Vector());
    const FVector Extent = (Box.GetExtent()-FVector(1.0)).ComponentMax(FVector(1.0));
    FHitResult Hit;
    // 정면은 방 쪽으로 남겨두고 뒤쪽 벽에만 붙임. 중간 장애물을 뚫고 이동하지 않음
    if (!GetWorld()->SweepSingleByChannel(Hit, Box.GetCenter(), Box.GetCenter()+Back*300.f,
        FQuat::Identity, ECC_Pawn, FCollisionShape::MakeBox(Extent), Params) || Hit.bStartPenetrating) return Transform;
    const AActor* Obstacle = Hit.GetActor();
    if (!Obstacle) return Transform;
    const FBox Wall = Obstacle->GetComponentsBoundingBox(true);
    const FVector Size = Wall.GetSize();
    // 얇고 긴 수직 벽만 대상으로 함. 책상/낮은 전시대에는 벽처럼 붙이지 않음
    if (Size.Z < 130.f || FMath::Min(Size.X,Size.Y)>50.f || FMath::Max(Size.X,Size.Y)<180.f) return Transform;
    bWallSide = true;
    FTransform Result = Transform;
    Result.AddToTranslation(Back * FMath::Max(0.f, Hit.Distance-5.f));
    return Result;
}

bool ACIFurnitureLayoutManager::IsSpaceClear(const ACIFurnitureSpawnPoint* Point, const FTransform& Transform,
    const FCollisionQueryParams& Params) const
{
    const FBox Box = CIFurnitureLayout::Bounds(Point, Transform);
    for (TActorIterator<ACIFurniturePassageClearance> It(GetWorld()); It; ++It)
    {
        const FBox Local = Box.TransformBy(It->ClearArea->GetComponentTransform().Inverse());
        const FVector E = It->ClearArea->GetUnscaledBoxExtent();
        if (Local.Intersect(FBox(-E,E))) return false;
    }
    // 경첩 한 점이 아니라 닫힌 문짝과 양쪽 접근 범위를 같이 비워 둠
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        if (It->IsA<ACIPushDoor>() || It->IsA<ACIVaultWindow>())
        {
            const FBox Reserved = It->GetComponentsBoundingBox(true).ExpandBy(FVector(90,90,100));
            if (Box.Intersect(Reserved)) return false;
        }
    }
    // 선택 여부와 관계없이 탈출구 앞 접근 공간은 가구로 막지 않음
    for (TActorIterator<ACIRandomExitPoint> It(GetWorld()); It; ++It)
    {
        FVector P = It->GetActorLocation(); P.Z = Box.GetCenter().Z;
        if (FVector::Dist2D(P, Box.GetClosestPointTo(P)) < 120.0) return false;
    }
    for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
    {
        FVector P=It->GetActorLocation(); P.Z=Box.GetCenter().Z;
        if (FVector::Dist2D(P,Box.GetClosestPointTo(P))<180.0) return false;
    }
    // 바닥에 닿는 면은 조금 줄여서 바닥 자체가 장애물로 잡히지 않게 함
    const FVector Extent = (Box.GetExtent() - FVector(2.0)).ComponentMax(FVector(1.0));
    if (GetWorld()->OverlapBlockingTestByChannel(Box.GetCenter(), FQuat::Identity, ECC_Visibility,
        FCollisionShape::MakeBox(Extent), Params)) return false;
    // 벽/고정 가구와의 틈도 확인함. 충돌이 꺼진 꽃병/액자 등은 통로 장애물로 세지 않음
    TArray<FOverlapResult> Neighbours;
    GetWorld()->OverlapMultiByChannel(Neighbours, Box.GetCenter(), FQuat::Identity, ECC_Pawn,
        FCollisionShape::MakeBox(Box.GetExtent()+FVector(FurniturePassageWidth,FurniturePassageWidth,0)), Params);
    for (const FOverlapResult& Neighbour : Neighbours)
    {
        const UPrimitiveComponent* Component = Neighbour.GetComponent();
        if (!Component || Component->GetCollisionResponseToChannel(ECC_Pawn)!=ECR_Block) continue;
        if (CIFurnitureLayout::NarrowGap(Box, Component->Bounds.GetBox(), FurniturePassageWidth)) return false;
    }
    // 아무 쪽 한 군데가 아니라 실제 서랍 앞쪽에 캐릭터가 설 자리가 있어야 함
    const FVector Front = Transform.TransformVectorNoScale(FRotator(0,Point->FrontYaw,0).Vector());
    const double Depth = FMath::Abs(Front.X)*Box.GetExtent().X + FMath::Abs(Front.Y)*Box.GetExtent().Y;
    FVector Start = Box.GetCenter()+Front*(Depth+48.0);
    Start.Z=Box.Min.Z+99.0;
    FHitResult Hit;
    return !GetWorld()->SweepSingleByProfile(Hit,Start,Start+Front*62.0,FQuat::Identity,TEXT("Pawn"),
        FCollisionShape::MakeCapsule(42,96),Params);
}

bool ACIFurnitureLayoutManager::GenerateLayout()
{
    if (!HasAuthority() || LayoutRevision != 0) return false;
    TArray<ACIFurnitureSpawnPoint*> Points;
    for (TActorIterator<ACIFurnitureSpawnPoint> It(GetWorld()); It; ++It) Points.Add(*It);
    Points.Sort([](const ACIFurnitureSpawnPoint& A, const ACIFurnitureSpawnPoint& B)
    {
        return A.GetName() < B.GetName();
    });
    if (Points.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("[FurnitureLayout] No spawn points. Match stays waiting."));
        return false;
    }

    LayoutSeed = SeedOverride >= 0 ? SeedOverride : static_cast<int32>(FPlatformTime::Cycles());
    if (!GenerateExitLayout()) return false;
    FRandomStream Random(LayoutSeed);
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(RandomFurniture), false, this);
    TArray<TArray<int32>> Choices;
    TArray<TArray<FTransform>> ResolvedCandidates;
    for (ACIFurnitureSpawnPoint* Point : Points)
    {
        TArray<int32> Valid;
        TArray<bool> WallSide;
        TArray<FTransform>& Resolved = ResolvedCandidates.AddDefaulted_GetRef();
        Resolved.SetNum(Point->CandidateOffsets.Num());
        WallSide.Init(false, Point->CandidateOffsets.Num());
        if (Point->FurnitureClass && Point->FurnitureMesh)
        {
            for (int32 I = 0; I < Point->CandidateOffsets.Num(); ++I)
            {
                bool bWall = false;
                Resolved[I] = ResolveWallPlacement(Point, Point->GetCandidateTransform(I), Params, bWall);
                WallSide[I] = bWall;
                if (IsSpaceClear(Point, Resolved[I], Params)) Valid.Add(I);
                else
                {
                    // 벽에 붙이면 출입구를 막는 후보는 원래의 안전한 위치로 다시 검사함
                    WallSide[I] = false;
                    Resolved[I] = Point->GetCandidateTransform(I);
                    if (IsSpaceClear(Point, Resolved[I], Params)) Valid.Add(I);
                }
            }
        }
        CIFurnitureLayout::Shuffle(Valid, Random);
        // 같은 조건 안에서는 랜덤 순서를 유지하되 벽에 붙는 후보부터 시도함
        Valid.StableSort([&WallSide](int32 A, int32 B) { return WallSide[A] && !WallSide[B]; });
        if (Valid.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("[FurnitureLayout] No clear candidate: %s. Match stays waiting."), *Point->GetName());
            return false;
        }
        Choices.Add(MoveTemp(Valid));
    }

    // 후보가 적은 묶음부터 배치함. 다른 가구와 겹치면 이전 선택으로 돌아가 다시 고름
    TArray<int32> Order;
    for (int32 I = 0; I < Points.Num(); ++I) Order.Add(I);
    Order.Sort([&Choices](int32 A, int32 B) { return Choices[A].Num() < Choices[B].Num(); });
    TArray<int32> Selected;
    Selected.Init(INDEX_NONE, Points.Num());
    TArray<FBox> Planned;
    TArray<FBox> PlannedFronts;
    TArray<bool> PlannedSearch;
    const double MinSearchDistanceSq = FMath::Square(static_cast<double>(FMath::Max(0.f, SearchFurnitureMinSpacing)));
    int32 Visits = 0;
    TFunction<bool(int32)> Plan = [&](int32 Depth)
    {
        if (Depth == Order.Num()) return true;
        if (++Visits > 30000) return false;
        const int32 Slot = Order[Depth];
        const bool bSearch = Points[Slot]->FurnitureClass->IsChildOf(ACISearchFurniture::StaticClass());
        for (int32 Choice : Choices[Slot])
        {
            const FBox Box = CIFurnitureLayout::Bounds(Points[Slot], ResolvedCandidates[Slot][Choice]);
            const FBox Front = CIFurnitureLayout::FrontSpace(Points[Slot], ResolvedCandidates[Slot][Choice]);
            bool bOverlap = false;
            // 수색가구끼리는 겹치지 않는 것만으로 부족해서 중심 간격도 확인함
            // 너무 가까우면 다른 후보를 고름. 은신가구에는 이 추가 조건을 적용하지 않음
            if (bSearch)
            {
                for (int32 J = 0; J < Planned.Num(); ++J)
                {
                    if (PlannedSearch[J] && FVector::DistSquared2D(Box.GetCenter(), Planned[J].GetCenter()) < MinSearchDistanceSq)
                    {
                        bOverlap = true;
                        break;
                    }
                }
            }
            for (const FBox& Other : Planned)
                if (Box.Intersect(Other) || CIFurnitureLayout::NarrowGap(Box, Other, FurniturePassageWidth)) { bOverlap = true; break; }
            for (int32 J=0; !bOverlap && J<Planned.Num(); ++J)
                if (Box.Intersect(PlannedFronts[J]) || Front.Intersect(Planned[J])) bOverlap=true;
            if (bOverlap) continue;
            Selected[Slot] = Choice;
            Planned.Add(Box);
            PlannedFronts.Add(Front);
            PlannedSearch.Add(bSearch);
            if (Plan(Depth + 1)) return true;
            Planned.Pop();
            PlannedFronts.Pop();
            PlannedSearch.Pop();
            Selected[Slot] = INDEX_NONE;
        }
        return false;
    };
    if (!Plan(0))
    {
        UE_LOG(LogTemp, Error, TEXT("[FurnitureLayout] Could not find a layout matching overlap/search spacing constraints. Match stays waiting."));
        return false;
    }

    // 맵에 정한 보상 개수는 유지하고, 수색가구 전체에 섞어서 배정함
    // 위치 추첨과 난수 흐름을 분리해서 보상 변경이 통로/가구 배치를 바꾸지 않게 함
    TArray<EItemType> RewardPool;
    TArray<int32> RewardOrder;
    for (const ACIFurnitureSpawnPoint* Point : Points)
    {
        if (!Point->FurnitureClass || !Point->FurnitureClass->IsChildOf(ACISearchFurniture::StaticClass())) continue;
        RewardPool.Add(IsValidCIItemType(Point->SearchReward) ? Point->SearchReward : EItemType::None);
        RewardOrder.Add(RewardOrder.Num());
    }
    FRandomStream RewardRandom(LayoutSeed ^ 0x2A91C47B);
    CIFurnitureLayout::Shuffle(RewardOrder, RewardRandom);
    int32 RewardIndex = 0;

    for (int32 I = 0; I < Points.Num(); ++I)
    {
        ACIFurnitureSpawnPoint* Point = Points[I];
        const FTransform Transform = ResolvedCandidates[I][Selected[I]];
        ACIFurniture* Furniture = GetWorld()->SpawnActorDeferred<ACIFurniture>(Point->FurnitureClass, Transform,
            nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn, ESpawnActorScaleMethod::OverrideRootScale);
        if (!Furniture)
        {
            for (const FCIFurnitureLayoutEntry& Entry : Layout) if (Entry.Actor) Entry.Actor->Destroy();
            Layout.Reset();
            return false;
        }
        Furniture->bAlwaysRelevant = true;
        Furniture->SetReplicateMovement(true);
        Furniture->Tags = Point->FurnitureTags;
        Furniture->Tags.AddUnique(TEXT("RandomFurniture"));
        UStaticMeshComponent* Mesh = Furniture->FindComponentByClass<UStaticMeshComponent>();
        Mesh->SetIsReplicated(true);
        Mesh->SetStaticMesh(Point->FurnitureMesh);
        Mesh->CanCharacterStepUpOn = ECB_No;
        // 서버가 뽑은 보상을 스폰 전에 넣음. 수색 때 다시 추첨하지 않아서 양쪽 역할이 같은 가구를 공유함
        if (Cast<ACISearchFurniture>(Furniture))
        {
            const EItemType DrawnReward = RewardPool[RewardOrder[RewardIndex++]];
            if (FEnumProperty* Reward = FindFProperty<FEnumProperty>(Furniture->GetClass(), TEXT("ItemToGive")))
            {
                Reward->GetUnderlyingProperty()->SetIntPropertyValue(Reward->ContainerPtrToValuePtr<void>(Furniture),
                    static_cast<int64>(DrawnReward));
            }
        }
        Furniture->FinishSpawning(Transform, false, nullptr, ESpawnActorScaleMethod::OverrideRootScale);
        FCIFurnitureLayoutEntry Entry;
        Entry.Actor = Furniture;
        Entry.Mesh = Point->FurnitureMesh;
        Entry.Transform = Transform;
        Layout.Add(Entry);
    }
    UE_LOG(LogTemp, Display, TEXT("[FurnitureRewards] Shuffled %d rewards on server, seed=%d"), RewardIndex, LayoutSeed);
    LayoutRevision = 1;
    ForceNetUpdate();
    UE_LOG(LogTemp, Display, TEXT("[FurnitureLayout] Generated %d actors, seed=%d signature=%s"),
        Layout.Num(), LayoutSeed, *GetLayoutSignature());
    return true;
}

bool ACIFurnitureLayoutManager::HasLocalLayout() const
{
    if (!bExitLayoutReady) return false;
    for (const FCIExitLayoutEntry& Entry : ExitLayout)
    {
        if (!IsValid(Entry.Point) || !Entry.Point->HasActorBegunPlay() || !Entry.Point->HasSelection() ||
            Entry.Point->IsActiveExit() != Entry.bSelected) return false;
    }
    if (LayoutRevision <= 0 || Layout.IsEmpty()) return false;
    for (const FCIFurnitureLayoutEntry& Entry : Layout)
    {
        if (!IsValid(Entry.Actor) || !Entry.Actor->HasActorBegunPlay() ||
            !Entry.Actor->GetActorTransform().Equals(Entry.Transform, 0.2f)) return false;
        const UStaticMeshComponent* Mesh = Entry.Actor->FindComponentByClass<UStaticMeshComponent>();
        if (!Mesh || !Mesh->IsRegistered() || Mesh->GetStaticMesh() != Entry.Mesh ||
            Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision) return false;
    }
    return true;
}

FString ACIFurnitureLayoutManager::GetLayoutSignature() const
{
    FString Positions;
    for (const FCIFurnitureLayoutEntry& Entry : Layout)
    {
        const FVector P = Entry.Transform.GetLocation();
        Positions += FString::Printf(TEXT("%.0f,%.0f,%.0f,%.0f;"), P.X, P.Y, P.Z, Entry.Transform.Rotator().Yaw);
    }
    for (const FName Id : GetSelectedExitIds()) Positions += Id.ToString() + TEXT(";");
    return FString::Printf(TEXT("%d:%08x"), LayoutSeed, FCrc::StrCrc32(*Positions));
}

void ACIFurnitureLayoutManager::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!HasAuthority())
    {
        if (LayoutRevision <= 0 || AppliedRevision == LayoutRevision || Layout.IsEmpty()) return;
        // 액터 참조와 메시가 모두 도착한 뒤 서버가 정한 배치를 한 번 적용함
        // BP 기본 크기로 생성되는 순서 차이가 있어도 최종 위치와 크기를 맞춰 줌
        for (const FCIFurnitureLayoutEntry& Entry : Layout)
        {
            if (!IsValid(Entry.Actor) || !Entry.Actor->HasActorBegunPlay() || !Entry.Mesh) return;
            const UStaticMeshComponent* Mesh = Entry.Actor->FindComponentByClass<UStaticMeshComponent>();
            if (!Mesh || !Mesh->IsRegistered()) return;
        }
        for (const FCIFurnitureLayoutEntry& Entry : Layout)
        {
            Entry.Actor->FindComponentByClass<UStaticMeshComponent>()->SetStaticMesh(Entry.Mesh);
            Entry.Actor->SetActorTransform(Entry.Transform, false, nullptr, ETeleportType::TeleportPhysics);
        }
        AppliedRevision = LayoutRevision;
        return;
    }
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* Player = It->Get();
        if (Player && !Player->FindComponentByClass<UCIFurnitureLayoutReadyComponent>())
        {
            auto* Ready = NewObject<UCIFurnitureLayoutReadyComponent>(Player);
            Player->AddInstanceComponent(Ready);
            Ready->RegisterComponent();
        }
    }
}

void ACIFurnitureLayoutManager::ConfirmPlayer(APlayerController* Player, int32 Revision)
{
    if (!HasAuthority() || !Player || Player->GetWorld() != GetWorld() || Revision != LayoutRevision || !HasLocalLayout()) return;
    if (!ReadyPlayers.Contains(Player))
    {
        ReadyPlayers.Add(Player);
        UE_LOG(LogTemp, Display, TEXT("[FurnitureLayout] Player confirmed: %s revision=%d"), *Player->GetName(), Revision);
    }
}

bool ACIFurnitureLayoutManager::IsPlayerReady(APlayerController* Player)
{
    const ACIFurnitureLayoutManager* Manager = Player ? Find(Player->GetWorld()) : nullptr;
    return !Manager || (Manager->HasLocalLayout() && Manager->ReadyPlayers.Contains(Player));
}

bool ACIFurnitureLayoutManager::AreAllPlayersReady(const UWorld* World)
{
    const ACIFurnitureLayoutManager* Manager = Find(World);
    if (!Manager) return true;
    if (!Manager->HasLocalLayout()) return false;
    int32 Count = 0;
    for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* Player = It->Get();
        const ACIPlayerState* State = Player ? Player->GetPlayerState<ACIPlayerState>() : nullptr;
        if (!State || State->PlayerRole == ECIPlayerRole::None || !Manager->ReadyPlayers.Contains(Player)) return false;
        ++Count;
    }
    return Count >= Manager->MinimumReadyPlayers;
}

void ACIFurnitureLayoutManager::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ACIFurnitureLayoutManager, Layout);
    DOREPLIFETIME(ACIFurnitureLayoutManager, LayoutRevision);
    DOREPLIFETIME(ACIFurnitureLayoutManager, LayoutSeed);
    DOREPLIFETIME(ACIFurnitureLayoutManager, ExitLayout);
    DOREPLIFETIME(ACIFurnitureLayoutManager, bExitLayoutReady);
}

bool ACIFurnitureLayoutManager::GenerateExitLayout()
{
    // [탈출구 디버그] 랜덤 탈출구 배치 함수가 실제로 실행되는지 확인
    UE_LOG(
        LogTemp,
        Warning,
        TEXT("[ExitDebug] GenerateExitLayout CALLED")
    );

    TArray<ACIRandomExitPoint*> Points;
    for (TActorIterator<ACIRandomExitPoint> It(GetWorld()); It; ++It) Points.Add(*It);
    // [탈출구 디버그] 서버에서 검색한 탈출구 후보 개수와 활성화할 개수
    UE_LOG(
        LogTemp,
        Warning,
        TEXT("[ExitDebug] FoundExits=%d / ActiveExitCount=%d"),
        Points.Num(),
        ActiveExitCount
    );
    Points.Sort([](const ACIRandomExitPoint& A, const ACIRandomExitPoint& B) { return A.ExitId.LexicalLess(B.ExitId); });
    TSet<FName> Ids;
    for (ACIRandomExitPoint* Point : Points)
    {
        if (Point->ExitId.IsNone() || Ids.Contains(Point->ExitId))
        {
            UE_LOG(LogTemp, Error, TEXT("[ExitLayout] Candidate IDs must be unique and nonempty."));
            return false;
        }
        Ids.Add(Point->ExitId);
    }
    // 후보가 없는 이전 맵도 가구 기능은 그대로 사용 가능함
    if (Points.IsEmpty())
    {
        // [탈출구 디버그] 탈출구 후보를 찾지 못한 경우
        UE_LOG(
            LogTemp,
            Error,
            TEXT("[ExitDebug] EXIT POINTS EMPTY - No exit candidates found!")
        );

        bExitLayoutReady = true;
        return true;
    }
    if (ActiveExitCount < 1 || Points.Num() <= ActiveExitCount)
    {
        UE_LOG(LogTemp, Error, TEXT("[ExitLayout] Need more candidates than active exits. Match stays waiting."));
        return false;
    }
    FRandomStream Random(LayoutSeed ^ 0x51ED270B);
    TArray<int32> Order;
    for (int32 I = 0; I < Points.Num(); ++I) Order.Add(I);
    CIFurnitureLayout::Shuffle(Order, Random);
    ExitLayout.Reset();
    for (int32 I = 0; I < Order.Num(); ++I)
    {
        FCIExitLayoutEntry Entry;
        Entry.Point = Points[Order[I]];
        Entry.bSelected = I < ActiveExitCount;
        Entry.Point->SetSelected(Entry.bSelected);
        ExitLayout.Add(Entry);
    }
    bExitLayoutReady = true;
    FString Selected;
    for (const FName Id : GetSelectedExitIds()) Selected += Id.ToString() + TEXT(" ");
    UE_LOG(LogTemp, Display, TEXT("[ExitLayout] Selected %d/%d: %s"), ActiveExitCount, Points.Num(), *Selected);
    return true;
}

TArray<FName> ACIFurnitureLayoutManager::GetSelectedExitIds() const
{
    TArray<FName> Result;
    for (const FCIExitLayoutEntry& Entry : ExitLayout)
        if (Entry.bSelected && IsValid(Entry.Point)) Result.Add(Entry.Point->ExitId);
    Result.Sort([](const FName A, const FName B) { return A.LexicalLess(B); });
    return Result;
}

void ACIFurnitureLayoutManager::RebuildLayoutCandidates()
{
#if WITH_EDITOR
    if (!GetWorld() || GetWorld()->IsGameWorld()) return;
    struct FNewCandidates { ACIFurnitureSpawnPoint* Point; TArray<FVector> Offsets; TArray<float> Yaws; };
    TArray<FNewCandidates> All;
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(FurnitureFacing),false,this);
    int32 Count=0;
    for (TActorIterator<ACIFurnitureSpawnPoint> It(GetWorld()); It; ++It)
    {
        ACIFurnitureSpawnPoint* Point=*It;
        if (!Point->FurnitureMesh || !Point->FurnitureClass) return;
        FNewCandidates New; New.Point=Point;
        const FQuat Base=Point->GetActorQuat();
        const FVector LocalCenter=Point->FurnitureMesh->GetBoundingBox().GetCenter()*Point->FurnitureScale;
        const FVector Center=Point->GetActorLocation()+Base.RotateVector(LocalCenter);
        const FBox Original=CIFurnitureLayout::Bounds(Point,FTransform(Base,Point->GetActorLocation(),Point->FurnitureScale));
        auto FloorAt = [&](const FVector& P) -> AActor*
        {
            FHitResult Hit;
            const FVector Start(P.X,P.Y,Original.Min.Z+12);
            GetWorld()->LineTraceSingleByChannel(Hit,Start,Start-FVector(0,0,60),ECC_Visibility,Params);
            return Hit.GetActor();
        };
        AActor* Floor=FloorAt(Center);
        FVector RoomCenter=Floor ? Floor->GetActorLocation() : Center;
        for (int32 X=-5;X<=5;++X) for (int32 Y=-5;Y<=5;++Y)
        {
            const FVector Offset(X*100,Y*100,0);
            const FVector CandidateCenter=Center+Offset;
            if (Floor && FloorAt(CandidateCenter)!=Floor) continue;
            FHitResult Path;
            if (GetWorld()->SweepSingleByChannel(Path,Center,CandidateCenter,FQuat::Identity,ECC_Visibility,
                FCollisionShape::MakeSphere(8),Params)) continue;
            float BestScore=-FLT_MAX, BestYaw=0;
            bool bFound=false;
            for (float Yaw : {0.f,90.f,180.f,270.f})
            {
                const FQuat Rotation=Base*FRotator(0,Yaw,0).Quaternion();
                const FTransform Transform(Rotation,CandidateCenter-Rotation.RotateVector(LocalCenter),Point->FurnitureScale);
                if (!IsSpaceClear(Point,Transform,Params)) continue;
                const FVector Front=Rotation.RotateVector(FRotator(0,Point->FrontYaw,0).Vector());
                const FVector Aim=(RoomCenter-CandidateCenter).GetSafeNormal2D();
                const float Score=FVector::DotProduct(Front,Aim);
                if (!bFound || Score>BestScore) { bFound=true; BestScore=Score; BestYaw=Yaw; }
            }
            if (bFound) { New.Offsets.Add(Offset); New.Yaws.Add(BestYaw); }
        }
        if (New.Offsets.IsEmpty())
        {
            UE_LOG(LogTemp,Error,TEXT("[FurnitureFacing] No candidate for %s. Existing data kept."),*Point->GetActorLabel());
            return;
        }
        Count+=New.Offsets.Num();
        All.Add(MoveTemp(New));
    }
    const FScopedTransaction Transaction(NSLOCTEXT("CIFurnitureLayout","Facing","Rebuild furniture facing"));
    for (FNewCandidates& New : All)
    {
        New.Point->Modify();
        New.Point->CandidateOffsets=MoveTemp(New.Offsets);
        New.Point->CandidateYawOffsets=MoveTemp(New.Yaws);
    }
    UE_LOG(LogTemp,Display,TEXT("[FurnitureFacing] Rebuilt %d groups with %d front-accessible candidates."),All.Num(),Count);
#endif
}

void ACIFurnitureLayoutManager::BuildSpawnPointsFromFurniture()
{
#if WITH_EDITOR
    if (!GetWorld() || GetWorld()->IsGameWorld()) return;
    TArray<ACIFurniture*> Furniture;
    TArray<AActor*> Plates;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(FurnitureCandidates), false, this);
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        if (ACIFurniture* Item = Cast<ACIFurniture>(*It)) { Furniture.Add(Item); Params.AddIgnoredActor(Item); }
        if (It->GetActorLabel().StartsWith(TEXT("SearchPlate_"))) { Plates.Add(*It); Params.AddIgnoredActor(*It); }
    }
    if (Furniture.IsEmpty()) return;
    const FScopedTransaction Transaction(NSLOCTEXT("CIFurnitureLayout", "BuildPoints", "Build furniture spawn points"));
    GetWorld()->GetCurrentLevel()->Modify();
    TArray<ACIFurnitureSpawnPoint*> Created;
    int32 CandidateCount = 0;
    for (ACIFurniture* Item : Furniture)
    {
        UStaticMeshComponent* Mesh = Item->FindComponentByClass<UStaticMeshComponent>();
        ACIFurnitureSpawnPoint* Point = GetWorld()->SpawnActor<ACIFurnitureSpawnPoint>(Item->GetActorLocation(), Item->GetActorRotation());
        Created.Add(Point);
        Point->FurnitureClass = Item->GetClass();
        Point->FurnitureMesh = Mesh->GetStaticMesh();
        Point->FurnitureScale = Mesh->GetComponentScale();
        Point->FurnitureTags = Item->Tags;
        Point->SetActorLabel(TEXT("Spawn_") + Item->GetActorLabel());
        Point->SetFolderPath(TEXT("RandomFurniture/Candidates"));
        if (FEnumProperty* Reward = FindFProperty<FEnumProperty>(Item->GetClass(), TEXT("ItemToGive")))
        {
            Point->SearchReward = static_cast<EItemType>(Reward->GetUnderlyingProperty()->GetSignedIntPropertyValue(
                Reward->ContainerPtrToValuePtr<void>(Item)));
        }
        TArray<FVector> Offsets = {FVector::ZeroVector};
        for (double D : {100.0, 200.0, 300.0})
        {
            Offsets.Append({FVector(D,0,0), FVector(-D,0,0), FVector(0,D,0), FVector(0,-D,0)});
        }
        Offsets.Append({FVector(100,100,0), FVector(-100,100,0), FVector(100,-100,0), FVector(-100,-100,0)});
        const FBox Original = CIFurnitureLayout::Bounds(Point, FTransform(Item->GetActorRotation(), Item->GetActorLocation(), Point->FurnitureScale));
        auto FloorAt = [&](const FVector& Position) -> AActor*
        {
            FHitResult Hit;
            const FVector Start(Position.X, Position.Y, Original.Min.Z + 15.0);
            GetWorld()->LineTraceSingleByChannel(Hit, Start, Start - FVector(0,0,100), ECC_Visibility, Params);
            return Hit.GetActor();
        };
        AActor* OriginalFloor = FloorAt(Original.GetCenter());
        for (const FVector& Offset : Offsets)
        {
            const FTransform Transform(Item->GetActorRotation(), Item->GetActorLocation() + Offset, Point->FurnitureScale);
            const FBox Box = CIFurnitureLayout::Bounds(Point, Transform);
            if (!IsSpaceClear(Point, Transform, Params) || (OriginalFloor && FloorAt(Box.GetCenter()) != OriginalFloor)) continue;
            // 후보가 벽 너머 다른 방으로 건너뛰지 않게 이동 구간도 확인함
            FHitResult AlongPath;
            if (GetWorld()->SweepSingleByChannel(AlongPath, Original.GetCenter(), Box.GetCenter(), FQuat::Identity,
                ECC_Visibility, FCollisionShape::MakeSphere(8.0f), Params)) continue;
            bool bReserved = false;
            for (TActorIterator<AActor> It(GetWorld()); It; ++It)
            {
                if (It->IsA<APlayerStart>() || It->GetClass()->GetName().Contains(TEXT("PushDoor")) || It->GetClass()->GetName().Contains(TEXT("VaultWindow")))
                {
                    FVector P = It->GetActorLocation(); P.Z = Box.GetCenter().Z;
                    const double Distance = FVector::Dist2D(P, Box.GetClosestPointTo(P));
                    if (Distance < (It->IsA<APlayerStart>() ? 180.0 : 120.0)) { bReserved = true; break; }
                }
            }
            if (bReserved) continue;
            // 최소 한쪽에는 캐릭터가 서서 상호작용할 공간을 남김
            bool bApproach = false;
            for (const FVector& Direction : {FVector(1,0,0), FVector(-1,0,0), FVector(0,1,0), FVector(0,-1,0)})
            {
                FVector P = Box.GetCenter() + Direction * (Direction.X != 0 ? Box.GetExtent().X + 55 : Box.GetExtent().Y + 55);
                P.Z = Box.Min.Z + 99;
                if (!GetWorld()->OverlapBlockingTestByProfile(P, FQuat::Identity, TEXT("Pawn"), FCollisionShape::MakeCapsule(42,96), Params))
                { bApproach = true; break; }
            }
            if (bApproach) Point->CandidateOffsets.Add(Offset);
        }
        if (Point->CandidateOffsets.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("[FurnitureLayout] Build aborted: no safe candidates for %s"), *Item->GetActorLabel());
            for (ACIFurnitureSpawnPoint* NewPoint : Created) NewPoint->Destroy();
            return;
        }
        CandidateCount += Point->CandidateOffsets.Num();
    }
    for (ACIFurniture* Item : Furniture) { Item->Modify(); Item->Destroy(); }
    for (AActor* Plate : Plates) { Plate->Modify(); Plate->Destroy(); }
    UE_LOG(LogTemp, Display, TEXT("[FurnitureLayout] Built %d groups with %d safe candidates. Removed %d fixed tabletop plates."),
        Created.Num(), CandidateCount, Plates.Num());
#endif
}
