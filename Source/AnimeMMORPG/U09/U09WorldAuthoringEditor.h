#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "U09WorldAuthoringEditor.generated.h"

// Isolated Editor-only Commandlet that authors /Game/AnimeMMORPG/Maps/L_U09_DungeonSlice
// with 3 progression rooms, 3 gates, Safe Hub, Checkpoints, cover geometry, and baked RecastNavMesh.
// Invocation: UnrealEditor-Cmd.exe AnimeMMORPG.uproject -run=U09BuildDungeonSlice -unattended -nop4
UCLASS()
class ANIMEMMORPG_API UU09BuildDungeonSliceCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    UU09BuildDungeonSliceCommandlet();
    virtual int32 Main(const FString& Params) override;

    static FString BuildDungeonSliceMap();
};
