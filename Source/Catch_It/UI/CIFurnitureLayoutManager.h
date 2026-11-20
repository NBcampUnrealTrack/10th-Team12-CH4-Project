#pragma once

#include "CoreMinimal.h"
#include "Engine/TargetPoint.h"
#include "Interaction/CIItemTypes.h"
#include "CIFurnitureLayoutManager.generated.h"

class ACIFurniture;
class UStaticMesh;
class ACIRandomExitPoint;
class UBoxComponent;
struct FCollisionQueryParams;

// 문짝이 없는 개구부도 가구로 막히지 않게 비워 두는 영역임
UCLASS()
class CATCH_IT_API ACIFurniturePassageClearance : public ATargetPoint
{
    GENERATED_BODY()
public:
    ACIFurniturePassageClearance();
    UPROPERTY(VisibleAnywhere, Category="Furniture")
    TObjectPtr<UBoxComponent> ClearArea;
};

// 한 가구가 놓일 수 있는 후보 묶음임. 묶음마다 하나만 뽑아서 방별 개수를 유지함
UCLASS()
class CATCH_IT_API ACIFurnitureSpawnPoint : public ATargetPoint
{
    GENERATED_BODY()
public:
    ACIFurnitureSpawnPoint();

    UPROPERTY(EditAnywhere, Category="Furniture")
    TSubclassOf<ACIFurniture> FurnitureClass;
    UPROPERTY(EditAnywhere, Category="Furniture")
    TObjectPtr<UStaticMesh> FurnitureMesh;
    UPROPERTY(EditAnywhere, Category="Furniture")
    FVector FurnitureScale = FVector::OneVector;
    // 월드 좌표 기준 이동 후보임. 문이나 벽이 바뀌면 후보도 다시 확인해야 함
    UPROPERTY(EditAnywhere, Category="Furniture")
    TArray<FVector> CandidateOffsets;
    // 위치마다 사용할 회전임. 메시 피벗 대신 바닥 면적 중심을 기준으로 회전함
    UPROPERTY(EditAnywhere, Category="Furniture")
    TArray<float> CandidateYawOffsets;
    // 현재 Kenney 서랍과 캐비닛 앞면은 로컬 -Y 방향임
    UPROPERTY(EditAnywhere, Category="Furniture")
    float FrontYaw = -90.0f;
    // 이 지점에 고정 지급하는 값이 아니라, 전체 보상 추첨 풀에 하나 추가하는 값임
    UPROPERTY(EditAnywhere, Category="Furniture")
    EItemType SearchReward = EItemType::None;
    UPROPERTY(EditAnywhere, Category="Furniture")
    TArray<FName> FurnitureTags;

    FTransform GetCandidateTransform(int32 Index) const;
};

USTRUCT()
struct FCIFurnitureLayoutEntry
{
    GENERATED_BODY()
    UPROPERTY()
    TObjectPtr<ACIFurniture> Actor;
    UPROPERTY()
    TObjectPtr<UStaticMesh> Mesh;
    UPROPERTY()
    FTransform Transform;
};

USTRUCT()
struct FCIExitLayoutEntry
{
    GENERATED_BODY()
    UPROPERTY()
    TObjectPtr<ACIRandomExitPoint> Point;
    UPROPERTY()
    bool bSelected = false;
};

// 서버만 가구를 생성함. 클라이언트는 추첨하지 않고 생성된 액터를 전달받음
UCLASS()
class CATCH_IT_API ACIFurnitureLayoutManager : public AActor
{
    GENERATED_BODY()
public:
    ACIFurnitureLayoutManager();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    static ACIFurnitureLayoutManager* Find(const UWorld* World);
    static bool IsPlayerReady(APlayerController* Player);
    static bool AreAllPlayersReady(const UWorld* World);
    void ConfirmPlayer(APlayerController* Player, int32 Revision);

    // 에디터에서 기존 가구를 안전 후보 지점으로 변환할 때 한 번 사용함
    UFUNCTION(CallInEditor, Category="Furniture")
    void BuildSpawnPointsFromFurniture();

    UFUNCTION(CallInEditor, Category="Furniture")
    void RebuildLayoutCandidates();

    UFUNCTION(BlueprintPure, Category="Furniture")
    bool HasLocalLayout() const;
    UFUNCTION(BlueprintPure, Category="Furniture")
    int32 GetLayoutRevision() const { return LayoutRevision; }
    UFUNCTION(BlueprintPure, Category="Furniture")
    FString GetLayoutSignature() const;

    UFUNCTION(BlueprintPure, Category="Exit")
    TArray<FName> GetSelectedExitIds() const;

    UPROPERTY(EditAnywhere, Category="Exit", meta=(ClampMin="1"))
    int32 ActiveExitCount = 2;

    // 수색가구 중심끼리 최소 3m 띄움. 방마다 정한 개수와 보상은 유지함
    UPROPERTY(EditAnywhere, Category="Furniture", meta=(ClampMin="0", Units="cm"))
    float SearchFurnitureMinSpacing = 300.f;

    // 가구 사이를 통로로 남길 때 필요한 최소 폭임. 벽에 맞붙은 부분은 예외임
    UPROPERTY(EditAnywhere, Category="Furniture", meta=(ClampMin="90", Units="cm"))
    float FurniturePassageWidth = 110.f;

    // -1이면 매판 다른 시드 사용함. 같은 배치를 재현할 때만 값을 지정함
    UPROPERTY(EditAnywhere, Category="Furniture")
    int32 SeedOverride = -1;
    UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category="Furniture")
    int32 LayoutSeed = 0;
    UPROPERTY(EditAnywhere, Category="Furniture", meta=(ClampMin="1"))
    int32 MinimumReadyPlayers = 2;

private:
    bool GenerateLayout();
    bool GenerateExitLayout();
    FTransform ResolveWallPlacement(const ACIFurnitureSpawnPoint* Point, const FTransform& Transform,
        const FCollisionQueryParams& Params, bool& bWallSide) const;
    bool IsSpaceClear(const ACIFurnitureSpawnPoint* Point, const FTransform& Transform,
        const FCollisionQueryParams& Params) const;
    UPROPERTY(Replicated)
    TArray<FCIFurnitureLayoutEntry> Layout;
    UPROPERTY(Replicated)
    TArray<FCIExitLayoutEntry> ExitLayout;
    UPROPERTY(Replicated)
    bool bExitLayoutReady = false;
    UPROPERTY(Replicated)
    int32 LayoutRevision = 0;
    // 클라이언트에서 최종 배치를 적용한 차수임. 수색 이후 상태는 덮어쓰지 않음
    int32 AppliedRevision = 0;
    TSet<TWeakObjectPtr<APlayerController>> ReadyPlayers;
};
