#include "U09PvPActors.h"
#include "Net/UnrealNetwork.h"

AU09PvPStateActor::AU09PvPStateActor()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    PrimaryActorTick.bCanEverTick = false;
}

void AU09PvPStateActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AU09PvPStateActor, InstanceId);
    DOREPLIFETIME(AU09PvPStateActor, MatchState);
    DOREPLIFETIME(AU09PvPStateActor, PhaseEndServerSeconds);
    DOREPLIFETIME(AU09PvPStateActor, FighterA);
    DOREPLIFETIME(AU09PvPStateActor, FighterB);
    DOREPLIFETIME(AU09PvPStateActor, StatusBannerText);
    DOREPLIFETIME(AU09PvPStateActor, FighterResults);
}

const FU09PvPResultSummary* AU09PvPStateActor::FindResultForCharacter(const FString& CharacterId) const
{
    for (const auto& Entry : FighterResults)
    {
        if (Entry.CharacterId == CharacterId)
            return &Entry.Summary;
    }
    if (!FighterResults.IsEmpty() && CharacterId.IsEmpty())
    {
        return &FighterResults[0].Summary;
    }
    return nullptr;
}
