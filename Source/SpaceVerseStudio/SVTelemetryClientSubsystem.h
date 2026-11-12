#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SVTelemetryClientSubsystem.generated.h"

class USimulationTelemetryService;
class UTurboLinkGrpcManager;
class USVSimulationSubsystem;

UCLASS()
class SPACEVERSESTUDIO_API USVTelemetryClientSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable, Category = "Telemetry")
    bool StartStreaming(
        const FString& RunId,
        const TArray<FString>& EntityIds,
        int32 IntervalMs = 100,
        int32 MaxUpdates = 0);

    UFUNCTION(BlueprintCallable, Category = "Telemetry")
    void StopStreaming();

    UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
    bool bIsStreaming = false;

    UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
    int64 ReceivedSnapshotCount = 0;

private:
    UPROPERTY(Transient)
    TObjectPtr<USimulationTelemetryService> TelemetryService = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UTurboLinkGrpcManager> TurboLinkManager = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<USVSimulationSubsystem> SimulationSubsystem = nullptr;
};
