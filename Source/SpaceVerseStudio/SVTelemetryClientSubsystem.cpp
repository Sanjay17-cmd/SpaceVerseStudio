#include "SVTelemetryClientSubsystem.h"

#include "Async/Async.h"
#include "SVSimulationSubsystem.h"
#include "TurboLinkGrpcUtilities.h"
#include "TurboLinkGrpcManager.h"
#include "SKeplerSpaceverseV1/SimulationService.h"
#include "SKeplerSpaceverseV1/SimulationMessage.h"

namespace
{
    constexpr int32 ExpectedSchemaMajor = 1;
    constexpr int32 ExpectedReferenceFrameCustom = 100;
    constexpr int32 ExpectedAxisRightHandedZUp = 1;
    constexpr int32 ExpectedLengthUnitKilometer = 2;
    constexpr int32 ExpectedVelocityUnitKilometerPerSecond = 2;
    constexpr int32 ExpectedAttitudeBodyToReference = 1;
    constexpr int32 ExpectedTimeScaleElapsed = 1;
    constexpr TCHAR ExpectedCustomFrame[] = TEXT("SV_TEST_EARTH_CENTRED_INERTIAL_RH_Z_UP");

    bool BuildValidatedState(
        const FGrpcKeplerSpaceverseV1StateSnapshot& Snapshot,
        const FString& ExpectedRunId,
        const TSet<FString>& ExpectedEntityIds,
        FSVSimulationState& OutState,
        FString& OutReason)
    {
        if (Snapshot.SchemaVersion != TEXT("1.0"))
        {
            OutReason = FString::Printf(TEXT("Unsupported schema version: %s"), *Snapshot.SchemaVersion);
            return false;
        }
        if (Snapshot.RunId != ExpectedRunId)
        {
            OutReason = TEXT("Snapshot run_id does not match requested run.");
            return false;
        }
        if (Snapshot.EntityId.IsEmpty() || !ExpectedEntityIds.Contains(Snapshot.EntityId))
        {
            OutReason = TEXT("Empty or unrequested entity_id.");
            return false;
        }
        if (!Snapshot.IsValid)
        {
            OutReason = TEXT("Producer marked snapshot invalid.");
            return false;
        }
        if (static_cast<int32>(Snapshot.ReferenceFrame) != ExpectedReferenceFrameCustom ||
            Snapshot.CustomReferenceFrame != ExpectedCustomFrame ||
            static_cast<int32>(Snapshot.AxisConvention) != ExpectedAxisRightHandedZUp)
        {
            OutReason = TEXT("Unsupported reference frame or axis convention.");
            return false;
        }
        if (static_cast<int32>(Snapshot.PositionUnit) != ExpectedLengthUnitKilometer ||
            static_cast<int32>(Snapshot.VelocityUnit) != ExpectedVelocityUnitKilometerPerSecond)
        {
            OutReason = TEXT("Unsupported position or velocity units.");
            return false;
        }
        if (static_cast<int32>(Snapshot.AttitudeConvention) != ExpectedAttitudeBodyToReference ||
            static_cast<int32>(Snapshot.SimulationTime.TimeScale) != ExpectedTimeScaleElapsed)
        {
            OutReason = TEXT("Unsupported attitude convention or simulation time scale.");
            return false;
        }

        const double PX = Snapshot.Position.X.Value;
        const double PY = Snapshot.Position.Y.Value;
        const double PZ = Snapshot.Position.Z.Value;
        const double VX = Snapshot.Velocity.X.Value;
        const double VY = Snapshot.Velocity.Y.Value;
        const double VZ = Snapshot.Velocity.Z.Value;
        const double QX = Snapshot.Attitude.X.Value;
        const double QY = Snapshot.Attitude.Y.Value;
        const double QZ = Snapshot.Attitude.Z.Value;
        const double QW = Snapshot.Attitude.W.Value;
        const double Elapsed = Snapshot.SimulationTime.ElapsedSeconds.Value;

        const double Values[] = { PX, PY, PZ, VX, VY, VZ, QX, QY, QZ, QW, Elapsed };
        for (double Value : Values)
        {
            if (!FMath::IsFinite(Value))
            {
                OutReason = TEXT("Snapshot contains non-finite numeric values.");
                return false;
            }
        }

        const double QuaternionNorm = QX * QX + QY * QY + QZ * QZ + QW * QW;
        if (FMath::Abs(QuaternionNorm - 1.0) > 1.0e-3 || Elapsed < 0.0)
        {
            OutReason = TEXT("Quaternion is not normalized or simulation time is negative.");
            return false;
        }

        OutState.EntityId = Snapshot.EntityId;
        OutState.ReferenceFrameId = Snapshot.CustomReferenceFrame;
        OutState.TimeScaleId = TEXT("TIME_SCALE_SIMULATION_ELAPSED");
        OutState.PositionUnit = TEXT("km");
        OutState.VelocityUnit = TEXT("km/s");
        OutState.PositionKm = FVector(PX, PY, PZ);
        OutState.VelocityKmPerSec = FVector(VX, VY, VZ);
        OutState.Attitude = FQuat(QX, QY, QZ, QW);
        OutState.SimulationTimeSeconds = Elapsed;
        OutState.SequenceNumber = static_cast<int64>(Snapshot.SequenceNumber.Value);
        return true;
    }
}

void USVTelemetryClientSubsystem::Deinitialize()
{
    StopStreaming();
    Super::Deinitialize();
}

bool USVTelemetryClientSubsystem::StartStreaming(
    const FString& RunId,
    const TArray<FString>& EntityIds,
    int32 IntervalMs,
    int32 MaxUpdates)
{
    if (bIsStreaming)
    {
        UE_LOG(LogTemp, Warning, TEXT("Telemetry stream already running."));
        return false;
    }
    if (RunId.IsEmpty() || EntityIds.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("Telemetry requires a RunId and at least one EntityId."));
        return false;
    }

    if (!GetGameInstance())
    {
        UE_LOG(LogTemp, Error, TEXT("Telemetry: GameInstance unavailable."));
        return false;
    }

    SimulationSubsystem = GetGameInstance()->GetSubsystem<USVSimulationSubsystem>();
    TurboLinkManager = UTurboLinkGrpcUtilities::GetTurboLinkGrpcManager(this);
    if (!SimulationSubsystem || !TurboLinkManager)
    {
        UE_LOG(LogTemp, Error, TEXT("Telemetry: required subsystem or TurboLink manager unavailable."));
        return false;
    }

    UGrpcService* BaseService = TurboLinkManager->MakeService(TEXT("SimulationTelemetryService"));
    TelemetryService = Cast<USimulationTelemetryService>(BaseService);
    if (!TelemetryService)
    {
        UE_LOG(LogTemp, Error, TEXT("Telemetry: could not create SimulationTelemetryService."));
        TurboLinkManager->ReleaseService(BaseService);
        return false;
    }

    TelemetryService->Connect();

    FGrpcKeplerSpaceverseV1StreamStateRequest Request;
    Request.RunId = RunId;
    Request.EntityIds = EntityIds;
    Request.MaxUpdates.Value = static_cast<uint32>(FMath::Max(0, MaxUpdates));
    Request.IntervalMs.Value = static_cast<uint32>(FMath::Clamp(IntervalMs, 20, 60000));
    Request.ClientName = TEXT("SpaceVerseStudio");

    TSet<FString> AllowedEntityIds;
    for (const FString& Id : EntityIds)
    {
        if (!Id.IsEmpty())
        {
            AllowedEntityIds.Add(Id);
        }
    }

    const FString RequestedRunId = RunId;
    TWeakObjectPtr<USVTelemetryClientSubsystem> WeakThis(this);
    bIsStreaming = true;
    ReceivedSnapshotCount = 0;

    TelemetryService->CallStreamStateSnapshots(
        Request,
        [WeakThis, RequestedRunId, AllowedEntityIds](
            const FGrpcResult& GrpcResult,
            const FGrpcKeplerSpaceverseV1StateSnapshot& Snapshot)
        {
            if (GrpcResult.GetCodeString() != TEXT("Ok"))
            {
                const FString Error = GrpcResult.GetMessageString();
                AsyncTask(ENamedThreads::GameThread, [WeakThis, Error]()
                {
                    if (USVTelemetryClientSubsystem* Self = WeakThis.Get())
                    {
                        UE_LOG(LogTemp, Warning, TEXT("Telemetry gRPC response: %s"), *Error);
                    }
                });
                return;
            }

            FSVSimulationState ParsedState;
            FString ValidationReason;
            if (!BuildValidatedState(Snapshot, RequestedRunId, AllowedEntityIds,
                ParsedState, ValidationReason))
            {
                AsyncTask(ENamedThreads::GameThread, [WeakThis, ValidationReason]()
                {
                    if (WeakThis.IsValid())
                    {
                        UE_LOG(LogTemp, Warning, TEXT("Rejected telemetry snapshot: %s"), *ValidationReason);
                    }
                });
                return;
            }

            // Do not touch UObjects in the gRPC completion callback. Hand the plain
            // validated value to the Game Thread before touching Unreal subsystems.
            AsyncTask(ENamedThreads::GameThread,
                [WeakThis, ParsedState]()
                {
                    if (USVTelemetryClientSubsystem* Self = WeakThis.Get())
                    {
                        if (Self->SimulationSubsystem)
                        {
                            Self->SimulationSubsystem->SetSimulationState(ParsedState);
                            ++Self->ReceivedSnapshotCount;

                            if (Self->ReceivedSnapshotCount <= 10 ||
                                Self->ReceivedSnapshotCount % 60 == 0)
                            {
                                UE_LOG(LogTemp, Display,
                                    TEXT("TELEMETRY APPLIED [%lld] Entity=%s Sequence=%lld"),
                                    Self->ReceivedSnapshotCount,
                                    *ParsedState.EntityId,
                                    ParsedState.SequenceNumber);
                            }
                        }
                    }
                });
        },
        [WeakThis]()
        {
            AsyncTask(ENamedThreads::GameThread, [WeakThis]()
            {
                if (USVTelemetryClientSubsystem* Self = WeakThis.Get())
                {
                    Self->bIsStreaming = false;
                    UE_LOG(LogTemp, Warning, TEXT("Telemetry stream finished."));
                }
            });
        });

    UE_LOG(LogTemp, Display, TEXT("Telemetry stream requested for run '%s' (%d entities)."),
        *RunId, AllowedEntityIds.Num());
    return true;
}

void USVTelemetryClientSubsystem::StopStreaming()
{
    if (TelemetryService && TurboLinkManager)
    {
        TurboLinkManager->ReleaseService(TelemetryService);
    }

    TelemetryService = nullptr;
    TurboLinkManager = nullptr;
    bIsStreaming = false;
}
