#include "SVSimulationSubsystem.h"

void USVSimulationSubsystem::SetSimulationState(const FSVSimulationState& State)
{
    if (State.EntityId.IsEmpty())
    {
        UE_LOG(LogTemp, Warning, TEXT("SimulationSubsystem: rejected snapshot with empty EntityId."));
        return;
    }

    if (!FMath::IsFinite(State.PositionKm.X) ||
        !FMath::IsFinite(State.PositionKm.Y) ||
        !FMath::IsFinite(State.PositionKm.Z) ||
        !FMath::IsFinite(State.VelocityKmPerSec.X) ||
        !FMath::IsFinite(State.VelocityKmPerSec.Y) ||
        !FMath::IsFinite(State.VelocityKmPerSec.Z) ||
        !FMath::IsFinite(State.SimulationTimeSeconds))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("SimulationSubsystem: rejected non-finite state for '%s'."), *State.EntityId);
        return;
    }

    if (const FSVSimulationState* Previous = EntStates.Find(State.EntityId))
    {
        if (State.SequenceNumber <= Previous->SequenceNumber)
        {
            UE_LOG(LogTemp, Verbose,
                TEXT("SimulationSubsystem: discarded stale sequence %lld for '%s' (latest %lld)."),
                State.SequenceNumber, *State.EntityId, Previous->SequenceNumber);
            return;
        }
    }

    EntStates.Add(State.EntityId, State);
    OnStateUpdated.Broadcast(State);
}

bool USVSimulationSubsystem::GetSimulationState(const FString& Id, FSVSimulationState& Out) const
{
    if (const FSVSimulationState* State = EntStates.Find(Id))
    {
        Out = *State;
        return true;
    }

    return false;
}
