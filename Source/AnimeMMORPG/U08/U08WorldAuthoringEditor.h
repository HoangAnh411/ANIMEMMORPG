#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "U08WorldAuthoringEditor.generated.h"

// Isolated Editor-only Commandlet that authors /Game/AnimeMMORPG/Maps/L_U08_PvESlice
// with baked RecastNavMesh, Safe Hub, Checkpoints, Storage Chest, cover geometry, and 8 PvE monsters.
// Invocation: UnrealEditor-Cmd.exe AnimeMMORPG.uproject -run=U08BuildPvESlice -unattended -nop4
UCLASS()
class ANIMEMMORPG_API UU08BuildPvESliceCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    UU08BuildPvESliceCommandlet();
    virtual int32 Main(const FString& Params) override;

    static FString BuildPvESliceMap();
};
