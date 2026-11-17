//살려주시요.....
#include "CIVaultWindow.h"
#include "Catch_ItCharacter.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"

#include "Engine/StaticMesh.h"
#include "Engine/World.h"

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

#include "State/CIPlayerState.h"

#include "UObject/ConstructorHelpers.h"


ACIVaultWindow::ACIVaultWindow()
{
    // 창턱 메시 생성
    Sill = CreateDefaultSubobject<UStaticMeshComponent>(
        TEXT("Sill")
    );

    SetRootComponent(Sill);

    // 경찰과 도둑 모두 일반 이동으로는 통과할 수 없다.
    Sill->SetCollisionProfileName(TEXT("BlockAll"));

    // 자동 Overlap 이벤트 사용 안 함
    Sill->SetGenerateOverlapEvents(false);

    // 기존 테스트용 큐브 메시 유지
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(
        TEXT("/Engine/BasicShapes/Cube.Cube")
    );

    if (Cube.Succeeded())
    {
        Sill->SetStaticMesh(Cube.Object);
    }

    // 기존의 OnComponentHit.AddDynamic()은 제거했다.
    //
    // 이제 창문에 충돌해도 자동으로 넘어가지 않는다.
    // 창문 넘기는 Character의 Spacebar 입력을 통해 실행한다.
}


bool ACIVaultWindow::IsWithinVaultRange(
    const ACharacter* Character
) const
{
    if (!IsValid(Character) || !Sill)
    {
        return false;
    }

    const UCapsuleComponent* Capsule =
        Character->GetCapsuleComponent();

    if (!Capsule)
    {
        return false;
    }

    // 창문의 중심에서 캐릭터까지의 방향
    const FVector Offset =
        Character->GetActorLocation() - GetActorLocation();

    // 기존 창문 코드와 동일하게
    // RightVector를 창문 통과 방향으로 사용한다.
    const FVector Across =
        GetActorRightVector().GetSafeNormal2D();

    // ForwardVector는 창문 좌우 길이 방향이다.
    const FVector Along =
        GetActorForwardVector().GetSafeNormal2D();

    if (Across.IsNearlyZero() || Along.IsNearlyZero())
    {
        return false;
    }

    // 창문을 기준으로 캐릭터가 앞뒤로 얼마나 떨어져 있는지
    const float AcrossDistance =
        FMath::Abs(FVector::DotProduct(Offset, Across));

    // 창문의 좌우 방향에서 얼마나 벗어나 있는지
    const float AlongDistance =
        FMath::Abs(FVector::DotProduct(Offset, Along));

    // 캐릭터 캡슐 반경만큼 접근 허용 범위에 여유를 준다.
    const float CapsuleRadius =
        Capsule->GetScaledCapsuleRadius();

    // 창문 앞뒤 접근 거리 검사
    if (AcrossDistance > MaxApproachDistance)
    {
        return false;
    }

    // 창문 좌우 범위 검사
    if (AlongDistance > WindowHalfWidth + CapsuleRadius)
    {
        return false;
    }

    // 다른 층의 창문을 잘못 감지하지 않도록 높이 차이 검사
    if (FMath::Abs(Offset.Z) > MaxVerticalDifference)
    {
        return false;
    }

    return true;
}
// 아 게임하고 싶다~~~~ ㅁ노라ㅣ머오퓨ㅑㅂ져퓨ㅜ쟈애ㅕㅠㅍ
// 젤다의 전설 시간의 오카리나 리메이크 아직 다 못 했다고..



bool ACIVaultWindow::TryVault(ACharacter* Character)
{
    // 실제 창문 넘기는 Dedicated Server에서만 실행한다.
    if (!HasAuthority() || !IsValid(Character) || !GetWorld())
    {
        return false;
    }

    const ACIPlayerState* State =
        Character->GetPlayerState<ACIPlayerState>();

    // 도둑만 창문을 넘을 수 있다.
    if (!State || State->PlayerRole != ECIPlayerRole::Thief)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("[Vault] Blocked - Not Thief")
        );

        return false;
    }


    if (!IsWithinVaultRange(Character))
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("[Vault] Blocked - Too Far From Window")
        );

        return false;
    }

    
    // 캐릭터 이동 상태 확인
    UCharacterMovementComponent* Movement =
        Character->GetCharacterMovement();

    // 현재는 지상에 있는 캐릭터만 창문을 넘도록 제한한다.
    if (!Movement || !Movement->IsMovingOnGround())
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("[Vault] Blocked - Character Not Grounded")
        );

        return false;
    }

    
    // 캐릭터 Capsule 확인
    const UCapsuleComponent* Capsule =
        Character->GetCapsuleComponent();

    if (!Capsule || !Sill)
    {
        return false;
    }

   
    // 5. 창문 통과 방향 계산
    // 창문 로컬 Y축을 통과 방향으로 사용한다.
    const FVector Across =
        GetActorRightVector().GetSafeNormal2D();

    if (Across.IsNearlyZero())
    {
        return false;
    }

    const FVector WindowOrigin =
        GetActorLocation();

    const FVector CharacterLocation =
        Character->GetActorLocation();

    // 캐릭터가 창문의 어느 쪽에 있는지 판단한다.
    const float Side =
        FVector::DotProduct(
            CharacterLocation - WindowOrigin,
            Across
        );

    // 착지 거리 계산
    // 기존 코드에서는 125cm로 고정되어 있었다.

    float SillHalfDepth = 0.0f;

    if (const UStaticMesh* SillMesh = Sill->GetStaticMesh())
    {
        // 창턱 메시의 로컬 Y축 절반 크기
        const float MeshHalfDepth =
            SillMesh->GetBounds().BoxExtent.Y;

        // 창턱 메시의 실제 월드 스케일 반영
        const float MeshScaleY =
            FMath::Abs(Sill->GetComponentScale().Y);

        SillHalfDepth =
            MeshHalfDepth * MeshScaleY;
    }

    // 캡슐이 창턱과 겹치지 않을 최소 거리
    const float MinimumLandingDistance =
        SillHalfDepth
        + Capsule->GetScaledCapsuleRadius()
        + LandingClearance;

    // 설정한 착지 거리와 최소 안전 거리 중 큰 값을 사용한다.
    const float FinalLandingDistance =
        FMath::Max(
            LandingDistance,
            MinimumLandingDistance
        );


    // 창문 반대편 착지 위치 계산
    // 현재 위치의 반대 방향으로 이동한다.
    const float LandingDirection =
        Side >= 0.0f ? -1.0f : 1.0f;

    FVector Destination =
        WindowOrigin
        + Across * LandingDirection * FinalLandingDistance;

    // 캐릭터 캡슐 중심 높이는 유지한다.
    Destination.Z = CharacterLocation.Z;


    // 착지 공간 충돌 검사
    // 캐릭터 자신은 검사 대상에서 제외한다.
    const FCollisionQueryParams Params(
        SCENE_QUERY_STAT(CIVaultWindowLanding),
        false,
        Character
    );

    // 착지할 위치에 벽, 가구, 다른 캐릭터 등이
    // 존재하는지 Capsule 크기로 확인한다.
    const bool bLandingBlocked =
        GetWorld()->OverlapBlockingTestByProfile(
            Destination,
            Capsule->GetComponentQuat(),
            Capsule->GetCollisionProfileName(),
            Capsule->GetCollisionShape(),
            Params
        );

    if (bLandingBlocked)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("[Vault] Blocked - Landing Position Occupied")
        );

        return false;
    }


    // 창문 넘기 실행
    // 기존 순간이동 대신 캐릭터의 포물선 이동을 시작한다.
    ACatch_ItCharacter* CatchCharacter =
        Cast<ACatch_ItCharacter>(Character);

    if (!CatchCharacter)
    {
        return false;
    }

    // 캐릭터의 창문 넘기 이동을 시작한다.
    if (!CatchCharacter->BeginVaultMovement(Destination))
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("[Vault] Failed - BeginVaultMovement")
        );

        return false;
    }


    // 넘기 완료 처리
    // 창문을 향해 이동하던 속도가 남지 않도록 정지한다.
    Movement->StopMovementImmediately();

    // 변경된 위치가 클라이언트에 반영되도록
    // 서버 네트워크 갱신을 요청한다.
    Character->ForceNetUpdate();

    UE_LOG(
        LogTemp,
        Warning,
        TEXT("[Vault] Success - %s crossed %s"),
        *Character->GetName(),
        *GetName()
    );

    return true;
}

//아........아무일도 없었다.
