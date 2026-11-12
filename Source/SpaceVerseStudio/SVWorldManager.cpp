#include "SVWorldManager.h"
#include "SVSpacecraftActor.h"
#include "EngineUtils.h"

ASVWorldManager::ASVWorldManager()
{
    PrimaryActorTick.bCanEverTick = false;
}

void ASVWorldManager::BeginPlay()
{
    Super::BeginPlay();

    if (!GetGameInstance())
    {
        UE_LOG(LogTemp, Error, TEXT("WorldManager: GameInstance unavailable."));
        return;
    }

    SimulationSubsystem = GetGameInstance()->GetSubsystem<USVSimulationSubsystem>();
    if (!SimulationSubsystem)
    {
        UE_LOG(LogTemp, Error, TEXT("WorldManager: SimulationSubsystem unavailable."));
        return;
    }

    SpacecraftByEntityId.Empty();
    for (TActorIterator<ASVSpacecraftActor> It(GetWorld()); It; ++It)
    {
        ASVSpacecraftActor* Spacecraft = *It;
        if (!IsValid(Spacecraft))
        {
            continue;
        }

        const FString Id = Spacecraft->TelemetryEntityId.TrimStartAndEnd();
        if (Id.IsEmpty())
        {
            UE_LOG(LogTemp, Warning,
                TEXT("WorldManager: %s has no TelemetryEntityId; it will not receive telemetry."),
                *GetNameSafe(Spacecraft));
            continue;
        }

        if (SpacecraftByEntityId.Contains(Id))
        {
            UE_LOG(LogTemp, Error, TEXT("WorldManager: Duplicate TelemetryEntityId '%s'."), *Id);
            continue;
        }

        SpacecraftByEntityId.Add(Id, Spacecraft);
        UE_LOG(LogTemp, Display, TEXT("WorldManager: mapped %s -> %s."),
            *Id, *GetNameSafe(Spacecraft));
    }

    SimulationSubsystem->OnStateUpdated.AddDynamic(
        this, &ASVWorldManager::HandleSimulationStateUpdated);

    UE_LOG(LogTemp, Display, TEXT("WorldManager initialized. Mapped spacecraft: %d"),
        SpacecraftByEntityId.Num());
}

void ASVWorldManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (SimulationSubsystem)
    {
        SimulationSubsystem->OnStateUpdated.RemoveDynamic(
            this, &ASVWorldManager::HandleSimulationStateUpdated);
    }

    SpacecraftByEntityId.Empty();
    Super::EndPlay(EndPlayReason);
}

void ASVWorldManager::HandleSimulationStateUpdated(FSVSimulationState NewState)
{
    if (TObjectPtr<ASVSpacecraftActor>* Found = SpacecraftByEntityId.Find(NewState.EntityId))
    {
        if (IsValid(Found->Get()))
        {
            Found->Get()->UpdateTelemetryState(NewState);
        }
    }
    else
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("WorldManager: no placed spacecraft mapped for entity '%s'."),
            *NewState.EntityId);
    }
}
