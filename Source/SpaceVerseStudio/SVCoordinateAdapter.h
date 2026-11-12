#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SVCoordinateAdapter.generated.h"

UCLASS()
class SPACEVERSESTUDIO_API USVCoordinateAdapter : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    // Visualization convention: 1 cm in Unreal represents 1 km in the simulation.
    // This keeps an Earth-sized body and local orbital scenes manageable.
    UFUNCTION(BlueprintPure, Category = "Sim|Coords")
    static FVector ToUnrealPos(const FVector& SimPosKm);

    // Convert a right-handed Z-up body-to-reference quaternion into Unreal's
    // left-handed Z-up coordinate basis (X unchanged, Y reflected, Z unchanged).
    UFUNCTION(BlueprintPure, Category = "Sim|Coords")
    static FQuat ToUnrealAttitude(const FQuat& SimAttitude);
};
