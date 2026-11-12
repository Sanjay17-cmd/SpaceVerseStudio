#include "SVCoordinateAdapter.h"

namespace
{
    // Scene-only compression. The authoritative telemetry remains in km.
    constexpr double SceneCentimetersPerKilometer = 1.0;
}

FVector USVCoordinateAdapter::ToUnrealPos(const FVector& SimPosKm)
{
    // RH Z-up -> UE LH Z-up: reflect Y.
    return FVector(
        SimPosKm.X * SceneCentimetersPerKilometer,
        -SimPosKm.Y * SceneCentimetersPerKilometer,
        SimPosKm.Z * SceneCentimetersPerKilometer);
}

FQuat USVCoordinateAdapter::ToUnrealAttitude(const FQuat& SimAttitude)
{
    // Quaternion vector part is an axial vector under the handedness reflection.
    FQuat Result(-SimAttitude.X, SimAttitude.Y, -SimAttitude.Z, SimAttitude.W);
    Result.Normalize();
    return Result;
}
