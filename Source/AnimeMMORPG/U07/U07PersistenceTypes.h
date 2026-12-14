#pragma once

#include "CoreMinimal.h"
#include "U06/U06SkillTypes.h"
#include "U07PersistenceTypes.generated.h"

class FJsonObject;

// Cosmetic-only temporary blockout appearance (U07-Q3, catalog_manifest_v1.json).
// Hard guarantee: 0 impact on MaxHP, AttackFactor, Defense, Capsule, or Hurtbox geometry.
USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU07AppearanceSpec
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="U07") int32 BodyPreset = 0;     // 0..2
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="U07") int32 PrimaryTintId = 0;  // 0..7
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="U07") int32 AccentTintId = 0;   // 0..7
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="U07") int32 HairPreset = 0;     // 0..3

    bool IsValid() const
    {
        return BodyPreset >= 0 && BodyPreset <= 2
            && PrimaryTintId >= 0 && PrimaryTintId <= 7
            && AccentTintId >= 0 && AccentTintId <= 7
            && HairPreset >= 0 && HairPreset <= 3;
    }

    void ClampValid()
    {
        BodyPreset = FMath::Clamp(BodyPreset, 0, 2);
        PrimaryTintId = FMath::Clamp(PrimaryTintId, 0, 7);
        AccentTintId = FMath::Clamp(AccentTintId, 0, 7);
        HairPreset = FMath::Clamp(HairPreset, 0, 3);
    }

    bool operator==(const FU07AppearanceSpec& Other) const
    {
        return BodyPreset == Other.BodyPreset
            && PrimaryTintId == Other.PrimaryTintId
            && AccentTintId == Other.AccentTintId
            && HairPreset == Other.HairPreset;
    }

    bool operator!=(const FU07AppearanceSpec& Other) const { return !(*this == Other); }

    static FLinearColor ColorForTintId(int32 TintId);
};

// Replicated public/cosmetic identity for an authenticated U07 pawn.
// NEVER contains session tokens, passwords, tickets, lease_id, or server secrets.
USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU07RepCharacterIdentity
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U07") bool bHasPersistenceIdentity = false;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString CharacterId;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString CharacterName;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 Level = 1;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 XP = 0;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 SkillPointsUnspent = 0;
    UPROPERTY(BlueprintReadOnly, Category="U07") int64 GoldBalance = 0;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 BuildRevision = 1;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 StateVersion = 1;
    UPROPERTY(BlueprintReadOnly, Category="U07") FU07AppearanceSpec Appearance;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU07WalletEntry
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U07") FString CurrencyCode;
    UPROPERTY(BlueprintReadOnly, Category="U07") int64 Balance = 0;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU07ItemInstance
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U07") FString ItemInstanceId;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString ItemDefId;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString Container;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 SlotIndex = -1;
    UPROPERTY(BlueprintReadOnly, Category="U07") bool bHasSlotIndex = false;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 Quantity = 1;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 EnhanceLevel = 0;
    UPROPERTY(BlueprintReadOnly, Category="U07") bool bBoundToCharacter = false;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString InstanceMetaJson = TEXT("{}");
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU07SkillRankEntry
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U07") int32 SkillCode = 0;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 Rank = 1;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU07QuestRecord
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U07") FString QuestDefId;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString Status;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString ProgressJson = TEXT("{}");
    UPROPERTY(BlueprintReadOnly, Category="U07") FString AcceptedAtUtc;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString CompletedAtUtc;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString UpdatedAtUtc;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU07CharacterSnapshot
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U07") FString CharacterId;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString AccountId;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString Name;
    UPROPERTY(BlueprintReadOnly, Category="U07") FU07AppearanceSpec Appearance;
    UPROPERTY(BlueprintReadOnly, Category="U07") uint8 Profession = 0;
    UPROPERTY(BlueprintReadOnly, Category="U07") uint8 SpecTag = 0;
    UPROPERTY() TArray<uint32> SlotCodes;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 BuildRevision = 1;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 Level = 1;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 XP = 0;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 SkillPointsUnspent = 0;
    UPROPERTY(BlueprintReadOnly, Category="U07") TArray<FU07SkillRankEntry> SkillRanks;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString RespawnMap;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString RespawnAnchorId;
    UPROPERTY(BlueprintReadOnly, Category="U07") bool bHasLastSafePos = false;
    UPROPERTY(BlueprintReadOnly, Category="U07") FVector LastSafePosCm = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="U07") float LastSafeYaw = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 StateVersion = 1;
    UPROPERTY(BlueprintReadOnly, Category="U07") bool bActiveSession = false;
    UPROPERTY(BlueprintReadOnly, Category="U07") TArray<FU07WalletEntry> Wallets;
    UPROPERTY(BlueprintReadOnly, Category="U07") TArray<FU07ItemInstance> Items;
    UPROPERTY(BlueprintReadOnly, Category="U07") TArray<FU07QuestRecord> Quests;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString CreatedAtUtc;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString UpdatedAtUtc;

    int64 GetGold() const
    {
        for (const auto& W : Wallets)
            if (W.CurrencyCode == TEXT("gold")) return W.Balance;
        return 0;
    }

    TMap<uint32, int32> GetSkillRanksMap() const
    {
        TMap<uint32, int32> Out;
        for (const auto& E : SkillRanks)
            if (E.SkillCode > 0 && E.Rank >= 1) Out.Add(static_cast<uint32>(E.SkillCode), E.Rank);
        return Out;
    }

    FU07RepCharacterIdentity ToRepIdentity() const
    {
        FU07RepCharacterIdentity Out;
        Out.bHasPersistenceIdentity = !CharacterId.IsEmpty();
        Out.CharacterId = CharacterId;
        Out.CharacterName = Name;
        Out.Level = Level;
        Out.XP = XP;
        Out.SkillPointsUnspent = SkillPointsUnspent;
        Out.GoldBalance = GetGold();
        Out.BuildRevision = BuildRevision;
        Out.StateVersion = StateVersion;
        Out.Appearance = Appearance;
        return Out;
    }
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU07AccountSession
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U07") FString AccountId;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString Username;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString SessionId;
    // Held strictly in client RAM; never serialized to SaveGame, Config, or logs.
    FString SessionToken;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString ExpiresAtUtc;

    bool IsValid() const { return !AccountId.IsEmpty() && !SessionId.IsEmpty() && !SessionToken.IsEmpty(); }
    void Reset() { AccountId.Reset(); Username.Reset(); SessionId.Reset(); SessionToken.Reset(); ExpiresAtUtc.Reset(); }
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU07LeaseInfo
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U07") FString LeaseId;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 LeaseEpoch = 0;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString ServerId;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString ExpiresAtUtc;

    bool IsValid() const { return !LeaseId.IsEmpty() && LeaseEpoch >= 1; }
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU07JoinTicketPayload
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U07") int32 Version = 1;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString Jti;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString AccountId;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString SessionId;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString CharacterId;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString ServerId;
    UPROPERTY(BlueprintReadOnly, Category="U07") int64 IssuedAtEpoch = 0;
    UPROPERTY(BlueprintReadOnly, Category="U07") int64 ExpiresAtEpoch = 0;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString InstanceId;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString PartyId;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString InstanceMode;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU07JoinTicketResponse
{
    GENERATED_BODY()

    // Sensitive bearer-like short-lived ticket; never logged in full.
    FString Ticket;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString Jti;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString ExpiresAtUtc;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString ServerAddress;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString TargetServerId;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString InstanceId;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString PartyId;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString InstanceMode;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU07ApiError
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U07") int32 HttpStatus = 0;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString Code;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString Message;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString RequestId;
    UPROPERTY(BlueprintReadOnly, Category="U07") bool bRetryable = false;

    bool HasError() const { return !Code.IsEmpty(); }
    FString ToDisplayString() const
    {
        if (Code.IsEmpty()) return Message;
        if (Message.IsEmpty()) return Code;
        return FString::Printf(TEXT("[%s] %s"), *Code, *Message);
    }
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU07TransactionOp
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category="U07") FString Op;
    // Currency / XP
    UPROPERTY(BlueprintReadWrite, Category="U07") FString CurrencyCode = TEXT("gold");
    UPROPERTY(BlueprintReadWrite, Category="U07") int64 Amount = 0;
    // Items
    UPROPERTY(BlueprintReadWrite, Category="U07") FString ItemDefId;
    UPROPERTY(BlueprintReadWrite, Category="U07") FString ItemInstanceId;
    UPROPERTY(BlueprintReadWrite, Category="U07") int32 Quantity = 0;
    UPROPERTY(BlueprintReadWrite, Category="U07") bool bAllowOverflow = true;
    UPROPERTY(BlueprintReadWrite, Category="U07") bool bBound = false;
    UPROPERTY(BlueprintReadWrite, Category="U07") FString TargetContainer;
    UPROPERTY(BlueprintReadWrite, Category="U07") int32 TargetSlotIndex = -1;
    UPROPERTY(BlueprintReadWrite, Category="U07") bool bHasTargetSlotIndex = false;
    // Build & Skill Upgrade (U08.03)
    UPROPERTY(BlueprintReadWrite, Category="U07") uint8 Profession = 0;
    UPROPERTY(BlueprintReadWrite, Category="U07") uint8 SpecTag = 0;
    UPROPERTY() TArray<uint32> SlotCodes;
    UPROPERTY(BlueprintReadWrite, Category="U07") int32 ExpectedBuildRevision = 0;
    UPROPERTY(BlueprintReadWrite, Category="U07") int32 SkillCode = 0;
    UPROPERTY(BlueprintReadWrite, Category="U07") int32 DeltaRank = 1;
    // Quest
    UPROPERTY(BlueprintReadWrite, Category="U07") FString QuestDefId;
    UPROPERTY(BlueprintReadWrite, Category="U07") FString QuestStatus;
    UPROPERTY(BlueprintReadWrite, Category="U07") FString QuestProgressJson = TEXT("{}");
    // Respawn
    UPROPERTY(BlueprintReadWrite, Category="U07") FString RespawnMap;
    UPROPERTY(BlueprintReadWrite, Category="U07") FString RespawnAnchorId;
    UPROPERTY(BlueprintReadWrite, Category="U07") FVector LastSafePosCm = FVector::ZeroVector;
    UPROPERTY(BlueprintReadWrite, Category="U07") float LastSafeYaw = 0.f;

    static FU07TransactionOp MakeGrantCurrency(const FString& Code, int64 InAmount);
    static FU07TransactionOp MakeSpendCurrency(const FString& Code, int64 InAmount);
    static FU07TransactionOp MakeGrantItem(const FString& DefId, int32 Qty, bool bOverflow = true, bool bInBound = false);
    static FU07TransactionOp MakeConsumeItem(const FString& InItemInstanceId, int32 Qty);
    static FU07TransactionOp MakeMoveItem(const FString& InItemInstanceId, const FString& InTargetContainer, int32 InTargetSlotIndex);
    static FU07TransactionOp MakeEquipItem(const FString& InItemInstanceId, int32 InTargetSlotIndex = -1);
    static FU07TransactionOp MakeClaimOverflowItem(const FString& InItemInstanceId);
    static FU07TransactionOp MakeGrantXp(int64 InAmount);
    static FU07TransactionOp MakeUpdateBuild(uint8 InProf, uint8 InSpec, const TArray<uint32>& InSlots, int32 InExpectedBuildRev = 0);
    static FU07TransactionOp MakeUpgradeSkill(int32 InSkillCode, int32 InDeltaRank = 1);
    static FU07TransactionOp MakeRespecSkills();
    static FU07TransactionOp MakeUpdateQuest(const FString& InQuestId, const FString& InStatus, const FString& InProgressJson = TEXT("{}"));
    static FU07TransactionOp MakeUpdateRespawn(const FString& InMap, const FString& InAnchorId, const FVector& InPosCm, float InYaw);
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU07TransactionRequest
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category="U07") FString IdempotencyKey;
    UPROPERTY(BlueprintReadWrite, Category="U07") FString CharacterId;
    UPROPERTY(BlueprintReadWrite, Category="U07") FString LeaseId;
    UPROPERTY(BlueprintReadWrite, Category="U07") int32 LeaseEpoch = 0;
    UPROPERTY(BlueprintReadWrite, Category="U07") FString TxType;
    UPROPERTY(BlueprintReadWrite, Category="U07") FString Reason;
    UPROPERTY(BlueprintReadWrite, Category="U07") TArray<FU07TransactionOp> Operations;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU07TransactionReceipt
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U07") FString TxId;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString IdempotencyKey;
    UPROPERTY(BlueprintReadOnly, Category="U07") bool bIdempotentReplay = false;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString CharacterId;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 StateVersion = 0;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 BuildRevision = 0;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 Level = 1;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 XP = 0;
    UPROPERTY(BlueprintReadOnly, Category="U07") int32 SkillPointsUnspent = 0;
    UPROPERTY(BlueprintReadOnly, Category="U07") bool bHasSkillRanks = false;
    UPROPERTY(BlueprintReadOnly, Category="U07") TArray<FU07SkillRankEntry> SkillRanks;
    UPROPERTY(BlueprintReadOnly, Category="U07") bool bHasRespawn = false;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString RespawnMap;
    UPROPERTY(BlueprintReadOnly, Category="U07") FString RespawnAnchorId;
    UPROPERTY(BlueprintReadOnly, Category="U07") bool bHasLastSafePos = false;
    UPROPERTY(BlueprintReadOnly, Category="U07") FVector LastSafePosCm = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="U07") float LastSafeYaw = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="U07") TArray<FU07WalletEntry> Wallets;
    UPROPERTY(BlueprintReadOnly, Category="U07") bool bHasItems = false;
    UPROPERTY(BlueprintReadOnly, Category="U07") TArray<FU07ItemInstance> Items;
    UPROPERTY(BlueprintReadOnly, Category="U07") bool bHasQuests = false;
    UPROPERTY(BlueprintReadOnly, Category="U07") TArray<FU07QuestRecord> Quests;

    int64 GetGold() const
    {
        for (const auto& W : Wallets)
            if (W.CurrencyCode == TEXT("gold")) return W.Balance;
        return 0;
    }

    TMap<uint32, int32> GetSkillRanksMap() const
    {
        TMap<uint32, int32> Out;
        for (const auto& E : SkillRanks)
            if (E.SkillCode > 0 && E.Rank >= 1) Out.Add(static_cast<uint32>(E.SkillCode), E.Rank);
        return Out;
    }
};

// Pure C++ cryptographic primitives, JoinTicket HMAC-SHA256 verifier, and JSON codecs.
// 100% testable in headless Automation without network or server processes.
namespace AnimeMMORPG::U07
{
ANIMEMMORPG_API void Sha256(const uint8* Data, size_t Length, uint8 OutDigest[32]);
ANIMEMMORPG_API FString Sha256Hex(const FString& Utf8Text);
ANIMEMMORPG_API void HmacSha256(const uint8* Key, size_t KeyLength, const uint8* Message, size_t MessageLength, uint8 OutMac[32]);
ANIMEMMORPG_API bool ConstantTimeEquals(const uint8* A, const uint8* B, size_t Length);

ANIMEMMORPG_API FString Base64UrlEncode(const uint8* Data, size_t Length);
ANIMEMMORPG_API bool Base64UrlDecode(const FString& Encoded, TArray<uint8>& OutBytes);

ANIMEMMORPG_API FString SignJoinTicket(const FU07JoinTicketPayload& Payload, const FString& HmacSecret);
ANIMEMMORPG_API bool VerifyJoinTicket(
    const FString& Ticket,
    const FString& HmacSecret,
    const FString& ExpectedServerId,
    double NowEpochSeconds,
    double ClockSkewSeconds,
    FU07JoinTicketPayload& OutPayload,
    FU07ApiError& OutError);

ANIMEMMORPG_API TSharedRef<FJsonObject> AppearanceToJsonObject(const FU07AppearanceSpec& In);
ANIMEMMORPG_API bool AppearanceFromJsonObject(const TSharedPtr<FJsonObject>& Obj, FU07AppearanceSpec& Out);

ANIMEMMORPG_API TSharedRef<FJsonObject> CharacterSnapshotToJsonObject(const FU07CharacterSnapshot& In);
ANIMEMMORPG_API bool CharacterSnapshotFromJsonObject(const TSharedPtr<FJsonObject>& Obj, FU07CharacterSnapshot& Out);
ANIMEMMORPG_API FString SerializeJsonObject(const TSharedRef<FJsonObject>& Obj);
ANIMEMMORPG_API TSharedPtr<FJsonObject> ParseJsonObject(const FString& JsonText);

ANIMEMMORPG_API TSharedRef<FJsonObject> TransactionRequestToJsonObject(const FU07TransactionRequest& Req);
ANIMEMMORPG_API bool TransactionRequestFromJsonObject(const TSharedPtr<FJsonObject>& Obj, FU07TransactionRequest& Out);
ANIMEMMORPG_API bool TransactionReceiptFromJsonObject(const TSharedPtr<FJsonObject>& Obj, FU07TransactionReceipt& Out);
ANIMEMMORPG_API bool LeaseInfoFromJsonObject(const TSharedPtr<FJsonObject>& Obj, FU07LeaseInfo& Out);

ANIMEMMORPG_API bool ParseApiEnvelope(
    int32 HttpStatus,
    const FString& ResponseBody,
    TSharedPtr<FJsonObject>& OutData,
    FU07ApiError& OutError);

ANIMEMMORPG_API FString RedactSecretsForLog(const FString& Input, const TArray<FString>& Secrets);
}
