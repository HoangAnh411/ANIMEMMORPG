#include "U07PersistenceTypes.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include <cstring>

FLinearColor FU07AppearanceSpec::ColorForTintId(int32 TintId)
{
    static const FLinearColor Palette[8] = {
        FLinearColor(0.20f, 0.45f, 0.85f, 1.f), // 0: Cobalt
        FLinearColor(0.85f, 0.25f, 0.28f, 1.f), // 1: Crimson
        FLinearColor(0.22f, 0.72f, 0.45f, 1.f), // 2: Jade
        FLinearColor(0.90f, 0.72f, 0.22f, 1.f), // 3: Amber Gold
        FLinearColor(0.58f, 0.34f, 0.82f, 1.f), // 4: Amethyst
        FLinearColor(0.20f, 0.75f, 0.82f, 1.f), // 5: Cyan
        FLinearColor(0.88f, 0.88f, 0.92f, 1.f), // 6: Silver White
        FLinearColor(0.18f, 0.20f, 0.26f, 1.f), // 7: Obsidian
    };
    return Palette[FMath::Clamp(TintId, 0, 7)];
}

FU07TransactionOp FU07TransactionOp::MakeGrantCurrency(const FString& Code, int64 InAmount)
{
    FU07TransactionOp Op;
    Op.Op = TEXT("grant_currency");
    Op.CurrencyCode = Code;
    Op.Amount = InAmount;
    return Op;
}

FU07TransactionOp FU07TransactionOp::MakeSpendCurrency(const FString& Code, int64 InAmount)
{
    FU07TransactionOp Op;
    Op.Op = TEXT("spend_currency");
    Op.CurrencyCode = Code;
    Op.Amount = InAmount;
    return Op;
}

FU07TransactionOp FU07TransactionOp::MakeGrantItem(const FString& DefId, int32 Qty, bool bOverflow, bool bInBound)
{
    FU07TransactionOp Op;
    Op.Op = TEXT("grant_item");
    Op.ItemDefId = DefId;
    Op.Quantity = Qty;
    Op.bAllowOverflow = bOverflow;
    Op.bBound = bInBound;
    return Op;
}

FU07TransactionOp FU07TransactionOp::MakeConsumeItem(const FString& InItemInstanceId, int32 Qty)
{
    FU07TransactionOp Op;
    Op.Op = TEXT("consume_item");
    Op.ItemInstanceId = InItemInstanceId;
    Op.Quantity = Qty;
    return Op;
}

FU07TransactionOp FU07TransactionOp::MakeMoveItem(const FString& InItemInstanceId, const FString& InTargetContainer, int32 InTargetSlotIndex)
{
    FU07TransactionOp Op;
    Op.Op = TEXT("move_item");
    Op.ItemInstanceId = InItemInstanceId;
    Op.TargetContainer = InTargetContainer;
    Op.TargetSlotIndex = InTargetSlotIndex;
    Op.bHasTargetSlotIndex = true;
    return Op;
}

FU07TransactionOp FU07TransactionOp::MakeEquipItem(const FString& InItemInstanceId, int32 InTargetSlotIndex)
{
    FU07TransactionOp Op;
    Op.Op = TEXT("equip_item");
    Op.ItemInstanceId = InItemInstanceId;
    if (InTargetSlotIndex >= 0)
    {
        Op.TargetSlotIndex = InTargetSlotIndex;
        Op.bHasTargetSlotIndex = true;
    }
    return Op;
}

FU07TransactionOp FU07TransactionOp::MakeClaimOverflowItem(const FString& InItemInstanceId)
{
    FU07TransactionOp Op;
    Op.Op = TEXT("claim_overflow_item");
    Op.ItemInstanceId = InItemInstanceId;
    return Op;
}

FU07TransactionOp FU07TransactionOp::MakeGrantXp(int64 InAmount)
{
    FU07TransactionOp Op;
    Op.Op = TEXT("grant_xp");
    Op.Amount = InAmount;
    return Op;
}

FU07TransactionOp FU07TransactionOp::MakeUpdateBuild(uint8 InProf, uint8 InSpec, const TArray<uint32>& InSlots, int32 InExpectedBuildRev)
{
    FU07TransactionOp Op;
    Op.Op = TEXT("update_build");
    Op.Profession = InProf;
    Op.SpecTag = InSpec;
    Op.SlotCodes = InSlots;
    Op.ExpectedBuildRevision = InExpectedBuildRev;
    return Op;
}

FU07TransactionOp FU07TransactionOp::MakeUpgradeSkill(int32 InSkillCode, int32 InDeltaRank)
{
    FU07TransactionOp Op;
    Op.Op = TEXT("upgrade_skill");
    Op.SkillCode = InSkillCode;
    Op.DeltaRank = FMath::Max(1, InDeltaRank);
    return Op;
}

FU07TransactionOp FU07TransactionOp::MakeRespecSkills()
{
    FU07TransactionOp Op;
    Op.Op = TEXT("respec_skills");
    return Op;
}

FU07TransactionOp FU07TransactionOp::MakeUpdateQuest(const FString& InQuestId, const FString& InStatus, const FString& InProgressJson)
{
    FU07TransactionOp Op;
    Op.Op = TEXT("update_quest");
    Op.QuestDefId = InQuestId;
    Op.QuestStatus = InStatus;
    Op.QuestProgressJson = InProgressJson;
    return Op;
}

FU07TransactionOp FU07TransactionOp::MakeUpdateRespawn(const FString& InMap, const FString& InAnchorId, const FVector& InPosCm, float InYaw)
{
    FU07TransactionOp Op;
    Op.Op = TEXT("update_respawn");
    Op.RespawnMap = InMap;
    Op.RespawnAnchorId = InAnchorId;
    Op.LastSafePosCm = InPosCm;
    Op.LastSafeYaw = InYaw;
    return Op;
}

namespace AnimeMMORPG::U07
{
namespace
{
inline uint32 RotR(uint32 X, uint32 N) { return (X >> N) | (X << (32u - N)); }

static constexpr uint32 Sha256K[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

struct FSha256Ctx
{
    uint32 H[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };
    uint8 Block[64] = {};
    size_t BlockLen = 0;
    uint64 TotalBits = 0;

    void ProcessBlock(const uint8 B[64])
    {
        uint32 W[64];
        for (int32 I = 0; I < 16; ++I)
        {
            W[I] = (uint32(B[I * 4]) << 24)
                 | (uint32(B[I * 4 + 1]) << 16)
                 | (uint32(B[I * 4 + 2]) << 8)
                 | uint32(B[I * 4 + 3]);
        }
        for (int32 I = 16; I < 64; ++I)
        {
            const uint32 S0 = RotR(W[I - 15], 7) ^ RotR(W[I - 15], 18) ^ (W[I - 15] >> 3);
            const uint32 S1 = RotR(W[I - 2], 17) ^ RotR(W[I - 2], 19) ^ (W[I - 2] >> 10);
            W[I] = W[I - 16] + S0 + W[I - 7] + S1;
        }
        uint32 A = H[0], Bv = H[1], C = H[2], D = H[3], E = H[4], F = H[5], G = H[6], Hv = H[7];
        for (int32 I = 0; I < 64; ++I)
        {
            const uint32 S1 = RotR(E, 6) ^ RotR(E, 11) ^ RotR(E, 25);
            const uint32 Ch = (E & F) ^ ((~E) & G);
            const uint32 T1 = Hv + S1 + Ch + Sha256K[I] + W[I];
            const uint32 S0 = RotR(A, 2) ^ RotR(A, 13) ^ RotR(A, 22);
            const uint32 Maj = (A & Bv) ^ (A & C) ^ (Bv & C);
            const uint32 T2 = S0 + Maj;
            Hv = G; G = F; F = E; E = D + T1;
            D = C; C = Bv; Bv = A; A = T1 + T2;
        }
        H[0] += A; H[1] += Bv; H[2] += C; H[3] += D;
        H[4] += E; H[5] += F; H[6] += G; H[7] += Hv;
    }

    void Update(const uint8* Data, size_t Len)
    {
        for (size_t I = 0; I < Len; ++I)
        {
            Block[BlockLen++] = Data[I];
            if (BlockLen == 64)
            {
                ProcessBlock(Block);
                TotalBits += 512;
                BlockLen = 0;
            }
        }
    }

    void Final(uint8 Out[32])
    {
        TotalBits += uint64(BlockLen) * 8ull;
        Block[BlockLen++] = 0x80u;
        if (BlockLen > 56)
        {
            while (BlockLen < 64) Block[BlockLen++] = 0;
            ProcessBlock(Block);
            BlockLen = 0;
        }
        while (BlockLen < 56) Block[BlockLen++] = 0;
        for (int32 I = 7; I >= 0; --I)
            Block[BlockLen++] = uint8((TotalBits >> (I * 8)) & 0xFFu);
        ProcessBlock(Block);
        for (int32 I = 0; I < 8; ++I)
        {
            Out[I * 4]     = uint8((H[I] >> 24) & 0xFFu);
            Out[I * 4 + 1] = uint8((H[I] >> 16) & 0xFFu);
            Out[I * 4 + 2] = uint8((H[I] >> 8) & 0xFFu);
            Out[I * 4 + 3] = uint8(H[I] & 0xFFu);
        }
    }
};

static const char B64UrlAlphabet[65] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

int32 DecodeB64UrlChar(TCHAR Ch)
{
    if (Ch >= TEXT('A') && Ch <= TEXT('Z')) return int32(Ch - TEXT('A'));
    if (Ch >= TEXT('a') && Ch <= TEXT('z')) return int32(Ch - TEXT('a')) + 26;
    if (Ch >= TEXT('0') && Ch <= TEXT('9')) return int32(Ch - TEXT('0')) + 52;
    if (Ch == TEXT('-')) return 62;
    if (Ch == TEXT('_')) return 63;
    return -1;
}

FString QuoteJsonString(const FString& Str)
{
    FString Out;
    Out.Reserve(Str.Len() + 2);
    Out.AppendChar(TEXT('"'));
    for (TCHAR C : Str)
    {
        switch (C)
        {
        case TEXT('"'): Out += TEXT("\\\""); break;
        case TEXT('\\'): Out += TEXT("\\\\"); break;
        case TEXT('\b'): Out += TEXT("\\b"); break;
        case TEXT('\f'): Out += TEXT("\\f"); break;
        case TEXT('\n'): Out += TEXT("\\n"); break;
        case TEXT('\r'): Out += TEXT("\\r"); break;
        case TEXT('\t'): Out += TEXT("\\t"); break;
        default:
            if (static_cast<uint32>(C) < 0x20u)
                Out += FString::Printf(TEXT("\\u%04x"), static_cast<uint32>(C));
            else
                Out.AppendChar(C);
            break;
        }
    }
    Out.AppendChar(TEXT('"'));
    return Out;
}
} // namespace

void Sha256(const uint8* Data, size_t Length, uint8 OutDigest[32])
{
    FSha256Ctx Ctx;
    if (Data && Length > 0) Ctx.Update(Data, Length);
    Ctx.Final(OutDigest);
}

FString Sha256Hex(const FString& Utf8Text)
{
    FTCHARToUTF8 Conv(*Utf8Text);
    uint8 Digest[32];
    Sha256(reinterpret_cast<const uint8*>(Conv.Get()), static_cast<size_t>(Conv.Length()), Digest);
    return BytesToHex(Digest, 32).ToLower();
}

void HmacSha256(const uint8* Key, size_t KeyLength, const uint8* Message, size_t MessageLength, uint8 OutMac[32])
{
    uint8 KeyBlock[64];
    std::memset(KeyBlock, 0, sizeof(KeyBlock));
    if (KeyLength > 64)
    {
        Sha256(Key, KeyLength, KeyBlock);
    }
    else if (Key && KeyLength > 0)
    {
        std::memcpy(KeyBlock, Key, KeyLength);
    }

    uint8 IPad[64];
    uint8 OPad[64];
    for (size_t I = 0; I < 64; ++I)
    {
        IPad[I] = KeyBlock[I] ^ 0x36u;
        OPad[I] = KeyBlock[I] ^ 0x5cu;
    }

    uint8 InnerHash[32];
    FSha256Ctx Inner;
    Inner.Update(IPad, 64);
    if (Message && MessageLength > 0) Inner.Update(Message, MessageLength);
    Inner.Final(InnerHash);

    FSha256Ctx Outer;
    Outer.Update(OPad, 64);
    Outer.Update(InnerHash, 32);
    Outer.Final(OutMac);
}

bool ConstantTimeEquals(const uint8* A, const uint8* B, size_t Length)
{
    if (!A || !B) return false;
    uint8 Diff = 0;
    for (size_t I = 0; I < Length; ++I) Diff |= static_cast<uint8>(A[I] ^ B[I]);
    return Diff == 0;
}

FString Base64UrlEncode(const uint8* Data, size_t Length)
{
    FString Out;
    Out.Reserve(static_cast<int32>(((Length + 2) / 3) * 4));
    size_t I = 0;
    while (I + 3 <= Length)
    {
        const uint32 Triple = (uint32(Data[I]) << 16) | (uint32(Data[I + 1]) << 8) | uint32(Data[I + 2]);
        Out.AppendChar(static_cast<TCHAR>(B64UrlAlphabet[(Triple >> 18) & 0x3Fu]));
        Out.AppendChar(static_cast<TCHAR>(B64UrlAlphabet[(Triple >> 12) & 0x3Fu]));
        Out.AppendChar(static_cast<TCHAR>(B64UrlAlphabet[(Triple >> 6) & 0x3Fu]));
        Out.AppendChar(static_cast<TCHAR>(B64UrlAlphabet[Triple & 0x3Fu]));
        I += 3;
    }
    const size_t Rem = Length - I;
    if (Rem == 1)
    {
        const uint32 V = uint32(Data[I]) << 16;
        Out.AppendChar(static_cast<TCHAR>(B64UrlAlphabet[(V >> 18) & 0x3Fu]));
        Out.AppendChar(static_cast<TCHAR>(B64UrlAlphabet[(V >> 12) & 0x3Fu]));
    }
    else if (Rem == 2)
    {
        const uint32 V = (uint32(Data[I]) << 16) | (uint32(Data[I + 1]) << 8);
        Out.AppendChar(static_cast<TCHAR>(B64UrlAlphabet[(V >> 18) & 0x3Fu]));
        Out.AppendChar(static_cast<TCHAR>(B64UrlAlphabet[(V >> 12) & 0x3Fu]));
        Out.AppendChar(static_cast<TCHAR>(B64UrlAlphabet[(V >> 6) & 0x3Fu]));
    }
    return Out;
}

bool Base64UrlDecode(const FString& Encoded, TArray<uint8>& OutBytes)
{
    OutBytes.Reset();
    int32 Len = Encoded.Len();
    while (Len > 0 && Encoded[Len - 1] == TEXT('=')) --Len;
    if (Len == 0 || (Len % 4) == 1) return false;

    OutBytes.Reserve((Len * 3) / 4);
    uint32 Acc = 0;
    int32 Bits = 0;
    for (int32 I = 0; I < Len; ++I)
    {
        const int32 V = DecodeB64UrlChar(Encoded[I]);
        if (V < 0)
        {
            OutBytes.Reset();
            return false;
        }
        Acc = (Acc << 6) | static_cast<uint32>(V);
        Bits += 6;
        if (Bits >= 8)
        {
            Bits -= 8;
            OutBytes.Add(static_cast<uint8>((Acc >> Bits) & 0xFFu));
        }
    }
    if (Bits > 0)
    {
        const uint32 Mask = (1u << Bits) - 1u;
        if ((Acc & Mask) != 0)
        {
            OutBytes.Reset();
            return false;
        }
    }
    return true;
}

FString SignJoinTicket(const FU07JoinTicketPayload& Payload, const FString& HmacSecret)
{
    // Exact canonical sorted-key JSON matching Backend/U07/security.py::canonical_json:
    // Keys sorted alphabetically: acc, cid, exp, iat, [inst], jti, [mode], [pty], sid, srv, v
    FString Canonical = FString::Printf(
        TEXT("{\"acc\":%s,\"cid\":%s,\"exp\":%lld,\"iat\":%lld,"),
        *QuoteJsonString(Payload.AccountId),
        *QuoteJsonString(Payload.CharacterId),
        Payload.ExpiresAtEpoch,
        Payload.IssuedAtEpoch);
    if (!Payload.InstanceId.IsEmpty())
    {
        Canonical += FString::Printf(TEXT("\"inst\":%s,"), *QuoteJsonString(Payload.InstanceId));
    }
    Canonical += FString::Printf(TEXT("\"jti\":%s,"), *QuoteJsonString(Payload.Jti));
    if (!Payload.InstanceMode.IsEmpty())
    {
        Canonical += FString::Printf(TEXT("\"mode\":%s,"), *QuoteJsonString(Payload.InstanceMode));
    }
    if (!Payload.PartyId.IsEmpty())
    {
        Canonical += FString::Printf(TEXT("\"pty\":%s,"), *QuoteJsonString(Payload.PartyId));
    }
    Canonical += FString::Printf(
        TEXT("\"sid\":%s,\"srv\":%s,\"v\":%d}"),
        *QuoteJsonString(Payload.SessionId),
        *QuoteJsonString(Payload.ServerId),
        Payload.Version);

    FTCHARToUTF8 PayloadUtf8(*Canonical);
    const FString PayloadB64 = Base64UrlEncode(reinterpret_cast<const uint8*>(PayloadUtf8.Get()), static_cast<size_t>(PayloadUtf8.Length()));

    FTCHARToUTF8 SecretUtf8(*HmacSecret);
    FTCHARToUTF8 MsgUtf8(*PayloadB64);
    uint8 Mac[32];
    HmacSha256(
        reinterpret_cast<const uint8*>(SecretUtf8.Get()), static_cast<size_t>(SecretUtf8.Length()),
        reinterpret_cast<const uint8*>(MsgUtf8.Get()), static_cast<size_t>(MsgUtf8.Length()),
        Mac);

    return PayloadB64 + TEXT(".") + Base64UrlEncode(Mac, 32);
}

bool VerifyJoinTicket(
    const FString& Ticket,
    const FString& HmacSecret,
    const FString& ExpectedServerId,
    double NowEpochSeconds,
    double ClockSkewSeconds,
    FU07JoinTicketPayload& OutPayload,
    FU07ApiError& OutError)
{
    OutPayload = FU07JoinTicketPayload{};
    OutError = FU07ApiError{};

    auto Fail = [&](int32 Status, const TCHAR* Code, const TCHAR* Msg) -> bool
    {
        OutError.HttpStatus = Status;
        OutError.Code = Code;
        OutError.Message = Msg;
        OutError.bRetryable = false;
        return false;
    };

    if (HmacSecret.IsEmpty() || Ticket.IsEmpty())
        return Fail(401, TEXT("ERR_TICKET_INVALID"), TEXT("Join Ticket thiếu hoặc máy chủ chưa cấu hình khóa HMAC."));

    FString PayloadB64, SigB64;
    if (!Ticket.Split(TEXT("."), &PayloadB64, &SigB64) || PayloadB64.IsEmpty() || SigB64.IsEmpty() || SigB64.Contains(TEXT(".")))
        return Fail(401, TEXT("ERR_TICKET_INVALID"), TEXT("Cấu trúc Join Ticket không hợp lệ."));

    TArray<uint8> ActualSig;
    if (!Base64UrlDecode(SigB64, ActualSig) || ActualSig.Num() != 32)
        return Fail(401, TEXT("ERR_TICKET_INVALID"), TEXT("Chữ ký Join Ticket không hợp lệ."));

    FTCHARToUTF8 SecretUtf8(*HmacSecret);
    FTCHARToUTF8 MsgUtf8(*PayloadB64);
    uint8 ExpectedSig[32];
    HmacSha256(
        reinterpret_cast<const uint8*>(SecretUtf8.Get()), static_cast<size_t>(SecretUtf8.Length()),
        reinterpret_cast<const uint8*>(MsgUtf8.Get()), static_cast<size_t>(MsgUtf8.Length()),
        ExpectedSig);

    if (!ConstantTimeEquals(ActualSig.GetData(), ExpectedSig, 32))
        return Fail(401, TEXT("ERR_TICKET_INVALID"), TEXT("Chữ ký HMAC Join Ticket không khớp."));

    TArray<uint8> PayloadBytes;
    if (!Base64UrlDecode(PayloadB64, PayloadBytes) || PayloadBytes.IsEmpty())
        return Fail(401, TEXT("ERR_TICKET_INVALID"), TEXT("Không giải mã được payload Join Ticket."));

    FUTF8ToTCHAR PayloadChars(reinterpret_cast<const ANSICHAR*>(PayloadBytes.GetData()), PayloadBytes.Num());
    const FString PayloadJson(PayloadChars.Length(), PayloadChars.Get());
    const TSharedPtr<FJsonObject> Obj = ParseJsonObject(PayloadJson);
    if (!Obj.IsValid())
        return Fail(401, TEXT("ERR_TICKET_INVALID"), TEXT("Payload Join Ticket không phải JSON hợp lệ."));

    int32 Ver = 0;
    if (!Obj->TryGetNumberField(TEXT("v"), Ver) || Ver != 1)
        return Fail(401, TEXT("ERR_TICKET_INVALID"), TEXT("Phiên bản Join Ticket không hỗ trợ."));

    double IatVal = 0., ExpVal = 0.;
    if (!Obj->TryGetStringField(TEXT("jti"), OutPayload.Jti)
        || !Obj->TryGetStringField(TEXT("acc"), OutPayload.AccountId)
        || !Obj->TryGetStringField(TEXT("sid"), OutPayload.SessionId)
        || !Obj->TryGetStringField(TEXT("cid"), OutPayload.CharacterId)
        || !Obj->TryGetStringField(TEXT("srv"), OutPayload.ServerId)
        || !Obj->TryGetNumberField(TEXT("iat"), IatVal)
        || !Obj->TryGetNumberField(TEXT("exp"), ExpVal))
    {
        return Fail(401, TEXT("ERR_TICKET_INVALID"), TEXT("Join Ticket thiếu trường bắt buộc."));
    }
    if (OutPayload.Jti.IsEmpty() || OutPayload.AccountId.IsEmpty() || OutPayload.SessionId.IsEmpty()
        || OutPayload.CharacterId.IsEmpty() || OutPayload.ServerId.IsEmpty())
    {
        return Fail(401, TEXT("ERR_TICKET_INVALID"), TEXT("Trường định danh trong Join Ticket rỗng."));
    }

    OutPayload.Version = Ver;
    OutPayload.IssuedAtEpoch = static_cast<int64>(IatVal);
    OutPayload.ExpiresAtEpoch = static_cast<int64>(ExpVal);
    Obj->TryGetStringField(TEXT("inst"), OutPayload.InstanceId);
    Obj->TryGetStringField(TEXT("pty"), OutPayload.PartyId);
    Obj->TryGetStringField(TEXT("mode"), OutPayload.InstanceMode);

    if (!ExpectedServerId.IsEmpty() && OutPayload.ServerId != ExpectedServerId)
        return Fail(401, TEXT("ERR_TICKET_INVALID"), TEXT("Join Ticket không dành cho máy chủ này."));

    if (!FMath::IsFinite(NowEpochSeconds) || NowEpochSeconds > ExpVal + ClockSkewSeconds)
        return Fail(401, TEXT("ERR_TICKET_EXPIRED"), TEXT("Join Ticket đã hết hạn."));

    return true;
}

FString SerializeJsonObject(const TSharedRef<FJsonObject>& Obj)
{
    FString Out;
    const auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
    FJsonSerializer::Serialize(Obj, Writer);
    return Out;
}

TSharedPtr<FJsonObject> ParseJsonObject(const FString& JsonText)
{
    TSharedPtr<FJsonObject> Obj;
    const auto Reader = TJsonReaderFactory<TCHAR>::Create(JsonText);
    if (FJsonSerializer::Deserialize(Reader, Obj) && Obj.IsValid()) return Obj;
    return nullptr;
}

TSharedRef<FJsonObject> AppearanceToJsonObject(const FU07AppearanceSpec& In)
{
    auto Obj = MakeShared<FJsonObject>();
    Obj->SetNumberField(TEXT("body_preset"), In.BodyPreset);
    Obj->SetNumberField(TEXT("primary_tint_id"), In.PrimaryTintId);
    Obj->SetNumberField(TEXT("accent_tint_id"), In.AccentTintId);
    Obj->SetNumberField(TEXT("hair_preset"), In.HairPreset);
    return Obj;
}

bool AppearanceFromJsonObject(const TSharedPtr<FJsonObject>& Obj, FU07AppearanceSpec& Out)
{
    Out = FU07AppearanceSpec{};
    if (!Obj.IsValid()) return false;
    int32 Body = 0, Prim = 0, Acc = 0, Hair = 0;
    if (!Obj->TryGetNumberField(TEXT("body_preset"), Body)
        || !Obj->TryGetNumberField(TEXT("primary_tint_id"), Prim)
        || !Obj->TryGetNumberField(TEXT("accent_tint_id"), Acc)
        || !Obj->TryGetNumberField(TEXT("hair_preset"), Hair))
    {
        return false;
    }
    Out.BodyPreset = Body;
    Out.PrimaryTintId = Prim;
    Out.AccentTintId = Acc;
    Out.HairPreset = Hair;
    return Out.IsValid();
}

TSharedRef<FJsonObject> CharacterSnapshotToJsonObject(const FU07CharacterSnapshot& In)
{
    auto Obj = MakeShared<FJsonObject>();
    Obj->SetStringField(TEXT("character_id"), In.CharacterId);
    Obj->SetStringField(TEXT("account_id"), In.AccountId);
    Obj->SetStringField(TEXT("name"), In.Name);
    Obj->SetObjectField(TEXT("appearance"), AppearanceToJsonObject(In.Appearance));
    Obj->SetNumberField(TEXT("profession"), In.Profession);
    Obj->SetNumberField(TEXT("spec_tag"), In.SpecTag);
    TArray<TSharedPtr<FJsonValue>> Slots;
    for (uint32 Code : In.SlotCodes) Slots.Add(MakeShared<FJsonValueNumber>(static_cast<double>(Code)));
    Obj->SetArrayField(TEXT("slot_codes"), Slots);
    Obj->SetNumberField(TEXT("build_revision"), In.BuildRevision);
    Obj->SetNumberField(TEXT("level"), In.Level);
    Obj->SetNumberField(TEXT("xp"), In.XP);
    Obj->SetNumberField(TEXT("skill_points_unspent"), In.SkillPointsUnspent);
    auto RanksObj = MakeShared<FJsonObject>();
    for (const auto& R : In.SkillRanks)
        if (R.SkillCode > 0 && R.Rank >= 1) RanksObj->SetNumberField(FString::FromInt(R.SkillCode), R.Rank);
    Obj->SetObjectField(TEXT("skill_ranks"), RanksObj);
    Obj->SetStringField(TEXT("respawn_map"), In.RespawnMap);
    Obj->SetStringField(TEXT("respawn_anchor_id"), In.RespawnAnchorId);
    if (In.bHasLastSafePos)
    {
        auto Pos = MakeShared<FJsonObject>();
        Pos->SetNumberField(TEXT("x"), In.LastSafePosCm.X);
        Pos->SetNumberField(TEXT("y"), In.LastSafePosCm.Y);
        Pos->SetNumberField(TEXT("z"), In.LastSafePosCm.Z);
        Pos->SetNumberField(TEXT("yaw"), In.LastSafeYaw);
        Obj->SetObjectField(TEXT("last_safe_pos_cm"), Pos);
    }
    Obj->SetNumberField(TEXT("state_version"), In.StateVersion);
    Obj->SetBoolField(TEXT("active_session"), In.bActiveSession);

    auto WalletsObj = MakeShared<FJsonObject>();
    for (const auto& W : In.Wallets) WalletsObj->SetNumberField(W.CurrencyCode, static_cast<double>(W.Balance));
    Obj->SetObjectField(TEXT("wallets"), WalletsObj);

    TArray<TSharedPtr<FJsonValue>> ItemsArr;
    for (const auto& It : In.Items)
    {
        auto IObj = MakeShared<FJsonObject>();
        IObj->SetStringField(TEXT("item_instance_id"), It.ItemInstanceId);
        IObj->SetStringField(TEXT("item_def_id"), It.ItemDefId);
        IObj->SetStringField(TEXT("container"), It.Container);
        if (It.bHasSlotIndex) IObj->SetNumberField(TEXT("slot_index"), It.SlotIndex);
        else IObj->SetField(TEXT("slot_index"), MakeShared<FJsonValueNull>());
        IObj->SetNumberField(TEXT("quantity"), It.Quantity);
        IObj->SetNumberField(TEXT("enhance_level"), It.EnhanceLevel);
        IObj->SetBoolField(TEXT("bound_to_character"), It.bBoundToCharacter);
        if (auto Meta = ParseJsonObject(It.InstanceMetaJson)) IObj->SetObjectField(TEXT("instance_meta"), Meta);
        else IObj->SetObjectField(TEXT("instance_meta"), MakeShared<FJsonObject>());
        ItemsArr.Add(MakeShared<FJsonValueObject>(IObj));
    }
    Obj->SetArrayField(TEXT("items"), ItemsArr);

    TArray<TSharedPtr<FJsonValue>> QuestsArr;
    for (const auto& Q : In.Quests)
    {
        auto QObj = MakeShared<FJsonObject>();
        QObj->SetStringField(TEXT("quest_def_id"), Q.QuestDefId);
        QObj->SetStringField(TEXT("status"), Q.Status);
        if (auto Prog = ParseJsonObject(Q.ProgressJson)) QObj->SetObjectField(TEXT("progress"), Prog);
        else QObj->SetObjectField(TEXT("progress"), MakeShared<FJsonObject>());
        QObj->SetStringField(TEXT("accepted_at_utc"), Q.AcceptedAtUtc);
        QObj->SetStringField(TEXT("completed_at_utc"), Q.CompletedAtUtc);
        QObj->SetStringField(TEXT("updated_at_utc"), Q.UpdatedAtUtc);
        QuestsArr.Add(MakeShared<FJsonValueObject>(QObj));
    }
    Obj->SetArrayField(TEXT("quests"), QuestsArr);
    Obj->SetStringField(TEXT("created_at_utc"), In.CreatedAtUtc);
    Obj->SetStringField(TEXT("updated_at_utc"), In.UpdatedAtUtc);
    return Obj;
}

bool CharacterSnapshotFromJsonObject(const TSharedPtr<FJsonObject>& Obj, FU07CharacterSnapshot& Out)
{
    Out = FU07CharacterSnapshot{};
    if (!Obj.IsValid()) return false;
    if (!Obj->TryGetStringField(TEXT("character_id"), Out.CharacterId) || Out.CharacterId.IsEmpty()) return false;
    Obj->TryGetStringField(TEXT("account_id"), Out.AccountId);
    Obj->TryGetStringField(TEXT("name"), Out.Name);

    const TSharedPtr<FJsonObject>* AppObj = nullptr;
    if (Obj->TryGetObjectField(TEXT("appearance"), AppObj) && AppObj && AppObj->IsValid())
    {
        if (!AppearanceFromJsonObject(*AppObj, Out.Appearance)) Out.Appearance.ClampValid();
    }

    int32 Prof = 0, Spec = 0;
    Obj->TryGetNumberField(TEXT("profession"), Prof);
    Obj->TryGetNumberField(TEXT("spec_tag"), Spec);
    Out.Profession = static_cast<uint8>(FMath::Clamp(Prof, 0, 2));
    Out.SpecTag = static_cast<uint8>(FMath::Clamp(Spec, 0, 2));

    const TArray<TSharedPtr<FJsonValue>>* SlotsArr = nullptr;
    if (Obj->TryGetArrayField(TEXT("slot_codes"), SlotsArr) && SlotsArr)
    {
        for (const auto& Val : *SlotsArr)
        {
            double CodeD = 0.;
            if (Val.IsValid() && Val->TryGetNumber(CodeD))
                Out.SlotCodes.Add(static_cast<uint32>(CodeD));
        }
    }

    Obj->TryGetNumberField(TEXT("build_revision"), Out.BuildRevision);
    Obj->TryGetNumberField(TEXT("level"), Out.Level);
    Obj->TryGetNumberField(TEXT("xp"), Out.XP);
    Obj->TryGetNumberField(TEXT("skill_points_unspent"), Out.SkillPointsUnspent);
    const TSharedPtr<FJsonObject>* RanksObj = nullptr;
    if (Obj->TryGetObjectField(TEXT("skill_ranks"), RanksObj) && RanksObj && RanksObj->IsValid())
    {
        for (const auto& Pair : (*RanksObj)->Values)
        {
            double RankD = 0.;
            const int32 Code = FCString::Atoi(*Pair.Key);
            if (Code > 0 && Pair.Value.IsValid() && Pair.Value->TryGetNumber(RankD))
            {
                FU07SkillRankEntry Entry;
                Entry.SkillCode = Code;
                Entry.Rank = static_cast<int32>(RankD);
                Out.SkillRanks.Add(Entry);
            }
        }
        Out.SkillRanks.Sort([](const FU07SkillRankEntry& A, const FU07SkillRankEntry& B) { return A.SkillCode < B.SkillCode; });
    }
    Obj->TryGetStringField(TEXT("respawn_map"), Out.RespawnMap);
    Obj->TryGetStringField(TEXT("respawn_anchor_id"), Out.RespawnAnchorId);

    const TSharedPtr<FJsonObject>* PosObj = nullptr;
    if (Obj->TryGetObjectField(TEXT("last_safe_pos_cm"), PosObj) && PosObj && PosObj->IsValid())
    {
        double X = 0., Y = 0., Z = 0., Yaw = 0.;
        (*PosObj)->TryGetNumberField(TEXT("x"), X);
        (*PosObj)->TryGetNumberField(TEXT("y"), Y);
        (*PosObj)->TryGetNumberField(TEXT("z"), Z);
        (*PosObj)->TryGetNumberField(TEXT("yaw"), Yaw);
        Out.bHasLastSafePos = true;
        Out.LastSafePosCm = FVector(X, Y, Z);
        Out.LastSafeYaw = static_cast<float>(Yaw);
    }

    Obj->TryGetNumberField(TEXT("state_version"), Out.StateVersion);
    Obj->TryGetBoolField(TEXT("active_session"), Out.bActiveSession);

    const TSharedPtr<FJsonObject>* WalletsObj = nullptr;
    if (Obj->TryGetObjectField(TEXT("wallets"), WalletsObj) && WalletsObj && WalletsObj->IsValid())
    {
        for (const auto& Pair : (*WalletsObj)->Values)
        {
            double Bal = 0.;
            if (Pair.Value.IsValid() && Pair.Value->TryGetNumber(Bal))
            {
                FU07WalletEntry Entry;
                Entry.CurrencyCode = Pair.Key;
                Entry.Balance = static_cast<int64>(Bal);
                Out.Wallets.Add(MoveTemp(Entry));
            }
        }
    }

    const TArray<TSharedPtr<FJsonValue>>* ItemsArr = nullptr;
    if (Obj->TryGetArrayField(TEXT("items"), ItemsArr) && ItemsArr)
    {
        for (const auto& Val : *ItemsArr)
        {
            const TSharedPtr<FJsonObject>* IObj = nullptr;
            if (!Val.IsValid() || !Val->TryGetObject(IObj) || !IObj || !IObj->IsValid()) continue;
            FU07ItemInstance It;
            (*IObj)->TryGetStringField(TEXT("item_instance_id"), It.ItemInstanceId);
            (*IObj)->TryGetStringField(TEXT("item_def_id"), It.ItemDefId);
            (*IObj)->TryGetStringField(TEXT("container"), It.Container);
            int32 SIdx = -1;
            if ((*IObj)->TryGetNumberField(TEXT("slot_index"), SIdx))
            {
                It.bHasSlotIndex = true;
                It.SlotIndex = SIdx;
            }
            (*IObj)->TryGetNumberField(TEXT("quantity"), It.Quantity);
            (*IObj)->TryGetNumberField(TEXT("enhance_level"), It.EnhanceLevel);
            (*IObj)->TryGetBoolField(TEXT("bound_to_character"), It.bBoundToCharacter);
            const TSharedPtr<FJsonObject>* MetaObj = nullptr;
            if ((*IObj)->TryGetObjectField(TEXT("instance_meta"), MetaObj) && MetaObj && MetaObj->IsValid())
                It.InstanceMetaJson = SerializeJsonObject(MetaObj->ToSharedRef());
            Out.Items.Add(MoveTemp(It));
        }
    }

    const TArray<TSharedPtr<FJsonValue>>* QuestsArr = nullptr;
    if (Obj->TryGetArrayField(TEXT("quests"), QuestsArr) && QuestsArr)
    {
        for (const auto& Val : *QuestsArr)
        {
            const TSharedPtr<FJsonObject>* QObj = nullptr;
            if (!Val.IsValid() || !Val->TryGetObject(QObj) || !QObj || !QObj->IsValid()) continue;
            FU07QuestRecord Q;
            (*QObj)->TryGetStringField(TEXT("quest_def_id"), Q.QuestDefId);
            (*QObj)->TryGetStringField(TEXT("status"), Q.Status);
            const TSharedPtr<FJsonObject>* ProgObj = nullptr;
            if ((*QObj)->TryGetObjectField(TEXT("progress"), ProgObj) && ProgObj && ProgObj->IsValid())
                Q.ProgressJson = SerializeJsonObject(ProgObj->ToSharedRef());
            (*QObj)->TryGetStringField(TEXT("accepted_at_utc"), Q.AcceptedAtUtc);
            (*QObj)->TryGetStringField(TEXT("completed_at_utc"), Q.CompletedAtUtc);
            (*QObj)->TryGetStringField(TEXT("updated_at_utc"), Q.UpdatedAtUtc);
            Out.Quests.Add(MoveTemp(Q));
        }
    }

    Obj->TryGetStringField(TEXT("created_at_utc"), Out.CreatedAtUtc);
    Obj->TryGetStringField(TEXT("updated_at_utc"), Out.UpdatedAtUtc);
    return true;
}

TSharedRef<FJsonObject> TransactionRequestToJsonObject(const FU07TransactionRequest& Req)
{
    auto Obj = MakeShared<FJsonObject>();
    Obj->SetStringField(TEXT("idempotency_key"), Req.IdempotencyKey);
    Obj->SetStringField(TEXT("character_id"), Req.CharacterId);
    Obj->SetStringField(TEXT("lease_id"), Req.LeaseId);
    Obj->SetNumberField(TEXT("lease_epoch"), Req.LeaseEpoch);
    Obj->SetStringField(TEXT("tx_type"), Req.TxType);
    Obj->SetStringField(TEXT("reason"), Req.Reason);

    TArray<TSharedPtr<FJsonValue>> OpsArr;
    for (const auto& Op : Req.Operations)
    {
        auto O = MakeShared<FJsonObject>();
        O->SetStringField(TEXT("op"), Op.Op);
        if (Op.Op == TEXT("grant_currency") || Op.Op == TEXT("spend_currency"))
        {
            O->SetStringField(TEXT("currency_code"), Op.CurrencyCode);
            O->SetNumberField(TEXT("amount"), static_cast<double>(Op.Amount));
        }
        else if (Op.Op == TEXT("grant_item"))
        {
            O->SetStringField(TEXT("item_def_id"), Op.ItemDefId);
            O->SetNumberField(TEXT("quantity"), Op.Quantity);
            O->SetBoolField(TEXT("allow_overflow"), Op.bAllowOverflow);
            O->SetBoolField(TEXT("bound"), Op.bBound);
        }
        else if (Op.Op == TEXT("consume_item"))
        {
            O->SetStringField(TEXT("item_instance_id"), Op.ItemInstanceId);
            O->SetNumberField(TEXT("quantity"), Op.Quantity);
        }
        else if (Op.Op == TEXT("move_item"))
        {
            O->SetStringField(TEXT("item_instance_id"), Op.ItemInstanceId);
            O->SetStringField(TEXT("target_container"), Op.TargetContainer);
            O->SetNumberField(TEXT("target_slot_index"), Op.TargetSlotIndex);
        }
        else if (Op.Op == TEXT("equip_item"))
        {
            O->SetStringField(TEXT("item_instance_id"), Op.ItemInstanceId);
            if (Op.bHasTargetSlotIndex && Op.TargetSlotIndex >= 0)
                O->SetNumberField(TEXT("target_slot_index"), Op.TargetSlotIndex);
        }
        else if (Op.Op == TEXT("claim_overflow_item"))
        {
            O->SetStringField(TEXT("item_instance_id"), Op.ItemInstanceId);
        }
        else if (Op.Op == TEXT("grant_xp"))
        {
            O->SetNumberField(TEXT("amount"), static_cast<double>(Op.Amount));
        }
        else if (Op.Op == TEXT("update_build"))
        {
            O->SetNumberField(TEXT("profession"), Op.Profession);
            O->SetNumberField(TEXT("spec_tag"), Op.SpecTag);
            TArray<TSharedPtr<FJsonValue>> Slots;
            for (uint32 Code : Op.SlotCodes) Slots.Add(MakeShared<FJsonValueNumber>(static_cast<double>(Code)));
            O->SetArrayField(TEXT("slot_codes"), Slots);
            if (Op.ExpectedBuildRevision > 0)
                O->SetNumberField(TEXT("expected_build_revision"), Op.ExpectedBuildRevision);
        }
        else if (Op.Op == TEXT("upgrade_skill"))
        {
            O->SetNumberField(TEXT("skill_code"), Op.SkillCode);
            O->SetNumberField(TEXT("delta_rank"), FMath::Max(1, Op.DeltaRank));
        }
        else if (Op.Op == TEXT("respec_skills"))
        {
            // No extra fields required.
        }
        else if (Op.Op == TEXT("update_quest"))
        {
            O->SetStringField(TEXT("quest_def_id"), Op.QuestDefId);
            O->SetStringField(TEXT("status"), Op.QuestStatus);
            if (auto Prog = ParseJsonObject(Op.QuestProgressJson)) O->SetObjectField(TEXT("progress"), Prog);
            else O->SetObjectField(TEXT("progress"), MakeShared<FJsonObject>());
        }
        else if (Op.Op == TEXT("update_respawn"))
        {
            O->SetStringField(TEXT("respawn_map"), Op.RespawnMap);
            O->SetStringField(TEXT("respawn_anchor_id"), Op.RespawnAnchorId);
            auto Pos = MakeShared<FJsonObject>();
            Pos->SetNumberField(TEXT("x"), Op.LastSafePosCm.X);
            Pos->SetNumberField(TEXT("y"), Op.LastSafePosCm.Y);
            Pos->SetNumberField(TEXT("z"), Op.LastSafePosCm.Z);
            Pos->SetNumberField(TEXT("yaw"), Op.LastSafeYaw);
            O->SetObjectField(TEXT("last_safe_pos_cm"), Pos);
        }
        OpsArr.Add(MakeShared<FJsonValueObject>(O));
    }
    Obj->SetArrayField(TEXT("operations"), OpsArr);
    return Obj;
}

bool TransactionRequestFromJsonObject(const TSharedPtr<FJsonObject>& Obj, FU07TransactionRequest& Out)
{
    Out = FU07TransactionRequest{};
    if (!Obj.IsValid()) return false;
    if (!Obj->TryGetStringField(TEXT("idempotency_key"), Out.IdempotencyKey)) return false;
    Obj->TryGetStringField(TEXT("character_id"), Out.CharacterId);
    Obj->TryGetStringField(TEXT("lease_id"), Out.LeaseId);
    Obj->TryGetNumberField(TEXT("lease_epoch"), Out.LeaseEpoch);
    Obj->TryGetStringField(TEXT("tx_type"), Out.TxType);
    Obj->TryGetStringField(TEXT("reason"), Out.Reason);

    const TArray<TSharedPtr<FJsonValue>>* OpsArr = nullptr;
    if (Obj->TryGetArrayField(TEXT("operations"), OpsArr) && OpsArr)
    {
        for (const auto& Val : *OpsArr)
        {
            const TSharedPtr<FJsonObject>* O = nullptr;
            if (!Val.IsValid() || !Val->TryGetObject(O) || !O || !O->IsValid()) continue;
            FU07TransactionOp Op;
            (*O)->TryGetStringField(TEXT("op"), Op.Op);
            (*O)->TryGetStringField(TEXT("currency_code"), Op.CurrencyCode);
            double Amt = 0.;
            if ((*O)->TryGetNumberField(TEXT("amount"), Amt)) Op.Amount = static_cast<int64>(Amt);
            (*O)->TryGetStringField(TEXT("item_def_id"), Op.ItemDefId);
            (*O)->TryGetStringField(TEXT("item_instance_id"), Op.ItemInstanceId);
            (*O)->TryGetNumberField(TEXT("quantity"), Op.Quantity);
            (*O)->TryGetBoolField(TEXT("allow_overflow"), Op.bAllowOverflow);
            (*O)->TryGetBoolField(TEXT("bound"), Op.bBound);
            (*O)->TryGetStringField(TEXT("target_container"), Op.TargetContainer);
            int32 TSlot = -1;
            if ((*O)->TryGetNumberField(TEXT("target_slot_index"), TSlot))
            {
                Op.TargetSlotIndex = TSlot;
                Op.bHasTargetSlotIndex = true;
            }
            (*O)->TryGetNumberField(TEXT("skill_code"), Op.SkillCode);
            (*O)->TryGetNumberField(TEXT("delta_rank"), Op.DeltaRank);
            int32 P = 0, S = 0;
            if ((*O)->TryGetNumberField(TEXT("profession"), P)) Op.Profession = static_cast<uint8>(P);
            if ((*O)->TryGetNumberField(TEXT("spec_tag"), S)) Op.SpecTag = static_cast<uint8>(S);
            const TArray<TSharedPtr<FJsonValue>>* SlotsArr = nullptr;
            if ((*O)->TryGetArrayField(TEXT("slot_codes"), SlotsArr) && SlotsArr)
            {
                for (const auto& SV : *SlotsArr)
                {
                    double Code = 0.;
                    if (SV.IsValid() && SV->TryGetNumber(Code)) Op.SlotCodes.Add(static_cast<uint32>(Code));
                }
            }
            (*O)->TryGetNumberField(TEXT("expected_build_revision"), Op.ExpectedBuildRevision);
            (*O)->TryGetStringField(TEXT("quest_def_id"), Op.QuestDefId);
            (*O)->TryGetStringField(TEXT("status"), Op.QuestStatus);
            const TSharedPtr<FJsonObject>* ProgObj = nullptr;
            if ((*O)->TryGetObjectField(TEXT("progress"), ProgObj) && ProgObj && ProgObj->IsValid())
                Op.QuestProgressJson = SerializeJsonObject(ProgObj->ToSharedRef());
            (*O)->TryGetStringField(TEXT("respawn_map"), Op.RespawnMap);
            (*O)->TryGetStringField(TEXT("respawn_anchor_id"), Op.RespawnAnchorId);
            const TSharedPtr<FJsonObject>* PosObj = nullptr;
            if ((*O)->TryGetObjectField(TEXT("last_safe_pos_cm"), PosObj) && PosObj && PosObj->IsValid())
            {
                double X = 0., Y = 0., Z = 0., Yaw = 0.;
                (*PosObj)->TryGetNumberField(TEXT("x"), X);
                (*PosObj)->TryGetNumberField(TEXT("y"), Y);
                (*PosObj)->TryGetNumberField(TEXT("z"), Z);
                (*PosObj)->TryGetNumberField(TEXT("yaw"), Yaw);
                Op.LastSafePosCm = FVector(X, Y, Z);
                Op.LastSafeYaw = static_cast<float>(Yaw);
            }
            Out.Operations.Add(MoveTemp(Op));
        }
    }
    return true;
}

bool TransactionReceiptFromJsonObject(const TSharedPtr<FJsonObject>& Obj, FU07TransactionReceipt& Out)
{
    Out = FU07TransactionReceipt{};
    if (!Obj.IsValid()) return false;
    if (!Obj->TryGetStringField(TEXT("tx_id"), Out.TxId)) return false;
    Obj->TryGetStringField(TEXT("idempotency_key"), Out.IdempotencyKey);
    Obj->TryGetBoolField(TEXT("idempotent_replay"), Out.bIdempotentReplay);
    Obj->TryGetStringField(TEXT("character_id"), Out.CharacterId);
    Obj->TryGetNumberField(TEXT("state_version"), Out.StateVersion);
    Obj->TryGetNumberField(TEXT("build_revision"), Out.BuildRevision);
    Obj->TryGetNumberField(TEXT("level"), Out.Level);
    Obj->TryGetNumberField(TEXT("xp"), Out.XP);
    Obj->TryGetNumberField(TEXT("skill_points_unspent"), Out.SkillPointsUnspent);
    const TSharedPtr<FJsonObject>* RanksObj = nullptr;
    if (Obj->TryGetObjectField(TEXT("skill_ranks"), RanksObj) && RanksObj && RanksObj->IsValid())
    {
        Out.bHasSkillRanks = true;
        for (const auto& Pair : (*RanksObj)->Values)
        {
            double RankD = 0.;
            const int32 Code = FCString::Atoi(*Pair.Key);
            if (Code > 0 && Pair.Value.IsValid() && Pair.Value->TryGetNumber(RankD))
            {
                FU07SkillRankEntry Entry;
                Entry.SkillCode = Code;
                Entry.Rank = static_cast<int32>(RankD);
                Out.SkillRanks.Add(Entry);
            }
        }
        Out.SkillRanks.Sort([](const FU07SkillRankEntry& A, const FU07SkillRankEntry& B) { return A.SkillCode < B.SkillCode; });
    }
    if (Obj->TryGetStringField(TEXT("respawn_anchor_id"), Out.RespawnAnchorId))
    {
        Out.bHasRespawn = true;
        Obj->TryGetStringField(TEXT("respawn_map"), Out.RespawnMap);
        const TSharedPtr<FJsonObject>* PosObj = nullptr;
        if (Obj->TryGetObjectField(TEXT("last_safe_pos_cm"), PosObj) && PosObj && PosObj->IsValid())
        {
            double X = 0., Y = 0., Z = 0., Yaw = 0.;
            (*PosObj)->TryGetNumberField(TEXT("x"), X);
            (*PosObj)->TryGetNumberField(TEXT("y"), Y);
            (*PosObj)->TryGetNumberField(TEXT("z"), Z);
            (*PosObj)->TryGetNumberField(TEXT("yaw"), Yaw);
            Out.bHasLastSafePos = true;
            Out.LastSafePosCm = FVector(X, Y, Z);
            Out.LastSafeYaw = static_cast<float>(Yaw);
        }
    }
    const TSharedPtr<FJsonObject>* WalletsObj = nullptr;
    if (Obj->TryGetObjectField(TEXT("wallets"), WalletsObj) && WalletsObj && WalletsObj->IsValid())
    {
        for (const auto& Pair : (*WalletsObj)->Values)
        {
            double Bal = 0.;
            if (Pair.Value.IsValid() && Pair.Value->TryGetNumber(Bal))
            {
                FU07WalletEntry Entry;
                Entry.CurrencyCode = Pair.Key;
                Entry.Balance = static_cast<int64>(Bal);
                Out.Wallets.Add(MoveTemp(Entry));
            }
        }
    }
    const TArray<TSharedPtr<FJsonValue>>* ItemsArr = nullptr;
    if (Obj->TryGetArrayField(TEXT("items"), ItemsArr) && ItemsArr)
    {
        Out.bHasItems = true;
        for (const auto& Val : *ItemsArr)
        {
            const TSharedPtr<FJsonObject>* IObj = nullptr;
            if (!Val.IsValid() || !Val->TryGetObject(IObj) || !IObj || !IObj->IsValid()) continue;
            FU07ItemInstance It;
            (*IObj)->TryGetStringField(TEXT("item_instance_id"), It.ItemInstanceId);
            (*IObj)->TryGetStringField(TEXT("item_def_id"), It.ItemDefId);
            (*IObj)->TryGetStringField(TEXT("container"), It.Container);
            int32 SIdx = -1;
            if ((*IObj)->TryGetNumberField(TEXT("slot_index"), SIdx))
            {
                It.bHasSlotIndex = true;
                It.SlotIndex = SIdx;
            }
            (*IObj)->TryGetNumberField(TEXT("quantity"), It.Quantity);
            (*IObj)->TryGetNumberField(TEXT("enhance_level"), It.EnhanceLevel);
            (*IObj)->TryGetBoolField(TEXT("bound_to_character"), It.bBoundToCharacter);
            const TSharedPtr<FJsonObject>* MetaObj = nullptr;
            if ((*IObj)->TryGetObjectField(TEXT("instance_meta"), MetaObj) && MetaObj && MetaObj->IsValid())
                It.InstanceMetaJson = SerializeJsonObject(MetaObj->ToSharedRef());
            Out.Items.Add(MoveTemp(It));
        }
    }
    const TArray<TSharedPtr<FJsonValue>>* QuestsArr = nullptr;
    if (Obj->TryGetArrayField(TEXT("quests"), QuestsArr) && QuestsArr)
    {
        Out.bHasQuests = true;
        for (const auto& Val : *QuestsArr)
        {
            const TSharedPtr<FJsonObject>* QObj = nullptr;
            if (!Val.IsValid() || !Val->TryGetObject(QObj) || !QObj || !QObj->IsValid()) continue;
            FU07QuestRecord Q;
            (*QObj)->TryGetStringField(TEXT("quest_def_id"), Q.QuestDefId);
            (*QObj)->TryGetStringField(TEXT("status"), Q.Status);
            const TSharedPtr<FJsonObject>* ProgObj = nullptr;
            if ((*QObj)->TryGetObjectField(TEXT("progress"), ProgObj) && ProgObj && ProgObj->IsValid())
                Q.ProgressJson = SerializeJsonObject(ProgObj->ToSharedRef());
            (*QObj)->TryGetStringField(TEXT("accepted_at_utc"), Q.AcceptedAtUtc);
            (*QObj)->TryGetStringField(TEXT("completed_at_utc"), Q.CompletedAtUtc);
            (*QObj)->TryGetStringField(TEXT("updated_at_utc"), Q.UpdatedAtUtc);
            Out.Quests.Add(MoveTemp(Q));
        }
    }
    return true;
}

bool LeaseInfoFromJsonObject(const TSharedPtr<FJsonObject>& Obj, FU07LeaseInfo& Out)
{
    Out = FU07LeaseInfo{};
    if (!Obj.IsValid()) return false;
    if (!Obj->TryGetStringField(TEXT("lease_id"), Out.LeaseId)) return false;
    Obj->TryGetNumberField(TEXT("lease_epoch"), Out.LeaseEpoch);
    Obj->TryGetStringField(TEXT("server_id"), Out.ServerId);
    Obj->TryGetStringField(TEXT("expires_at_utc"), Out.ExpiresAtUtc);
    return Out.IsValid();
}

bool ParseApiEnvelope(
    int32 HttpStatus,
    const FString& ResponseBody,
    TSharedPtr<FJsonObject>& OutData,
    FU07ApiError& OutError)
{
    OutData.Reset();
    OutError = FU07ApiError{};
    OutError.HttpStatus = HttpStatus;

    const TSharedPtr<FJsonObject> Root = ParseJsonObject(ResponseBody);
    if (!Root.IsValid())
    {
        OutError.Code = (HttpStatus == 0) ? TEXT("ERR_NETWORK") : TEXT("ERR_BAD_JSON");
        OutError.Message = (HttpStatus == 0)
            ? TEXT("Không thể kết nối tới dịch vụ Backend U07.")
            : FString::Printf(TEXT("Phản hồi JSON không hợp lệ (HTTP %d)."), HttpStatus);
        OutError.bRetryable = (HttpStatus == 0 || HttpStatus >= 500);
        return false;
    }

    FString ReqId;
    Root->TryGetStringField(TEXT("request_id"), ReqId);
    OutError.RequestId = ReqId;

    bool bOk = false;
    Root->TryGetBoolField(TEXT("ok"), bOk);
    if (bOk && HttpStatus >= 200 && HttpStatus < 300)
    {
        const TSharedPtr<FJsonObject>* DataPtr = nullptr;
        if (Root->TryGetObjectField(TEXT("data"), DataPtr) && DataPtr && DataPtr->IsValid())
        {
            OutData = *DataPtr;
        }
        else
        {
            OutData = MakeShared<FJsonObject>();
        }
        OutError = FU07ApiError{};
        return true;
    }

    const TSharedPtr<FJsonObject>* ErrPtr = nullptr;
    if (Root->TryGetObjectField(TEXT("error"), ErrPtr) && ErrPtr && ErrPtr->IsValid())
    {
        (*ErrPtr)->TryGetStringField(TEXT("code"), OutError.Code);
        (*ErrPtr)->TryGetStringField(TEXT("message"), OutError.Message);
        (*ErrPtr)->TryGetBoolField(TEXT("retryable"), OutError.bRetryable);
    }
    if (OutError.Code.IsEmpty())
    {
        OutError.Code = FString::Printf(TEXT("ERR_HTTP_%d"), HttpStatus);
        OutError.Message = TEXT("Yêu cầu tới Backend U07 thất bại.");
    }
    return false;
}

FString RedactSecretsForLog(const FString& Input, const TArray<FString>& Secrets)
{
    FString Out = Input;
    for (const FString& Sec : Secrets)
    {
        if (Sec.Len() >= 4)
        {
            Out.ReplaceInline(*Sec, TEXT("[REDACTED]"), ESearchCase::CaseSensitive);
        }
    }
    return Out;
}
}
