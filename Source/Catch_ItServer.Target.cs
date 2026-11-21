using UnrealBuildTool;
using System.Collections.Generic;

// Catch_It Dedicated Server 빌드 설정
public class Catch_ItServerTarget : TargetRules
{
    public Catch_ItServerTarget(TargetInfo Target) : base(Target)
    {
        // 데디케이트 서버 전용 실행 파일 생성
        Type = TargetType.Server;

        // UE5 기본 빌드 설정
        DefaultBuildSettings = BuildSettingsVersion.V5;

        // Unreal Engine 5.6 헤더 포함 순서 적용
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;

        // Catch_It 게임 모듈 포함
        ExtraModuleNames.Add("Catch_It");
    }
}