#include "SVSpacecraftActor.h"
#include "Components/StaticMeshComponent.h"
#include "SVCoordinateAdapter.h"

ASVSpacecraftActor::ASVSpacecraftActor()
{
    PrimaryActorTick.bCanEverTick = false;

    SpacecraftMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SpacecraftMesh"));
    SetRootComponent(SpacecraftMesh);
}

void ASVSpacecraftActor::UpdateTelemetryState(const FSVSimulationState& NewState)
{
    if (!TelemetryEntityId.IsEmpty() && NewState.EntityId != TelemetryEntityId)
    {
        return;
    }

    TelemetryState = NewState;

    // Scene coordinates are visualization-only (1 cm per simulation km).
    SetActorLocation(USVCoordinateAdapter::ToUnrealPos(NewState.PositionKm));
    SetActorRotation(USVCoordinateAdapter::ToUnrealAttitude(NewState.Attitude));
}

FSVSimulationState ASVSpacecraftActor::GetTelemetryState() const
{
    return TelemetryState;
}
