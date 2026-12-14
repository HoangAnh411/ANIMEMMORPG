#include "U07BackendSubsystem.h"
#include "U07AuthFlowWidgets.h"
#include "U01/U01Character.h"
#include "U01/U01PlayerController.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02VitalComponent.h"
#include "U02/U02CollisionWorld.h"
#include "U03/U03Encounter.h"
#include "U06/U06KiemVuCatalog.h"
#include "U06/U06CoXaCatalog.h"
#include "U08/U08PlayerProgressComponent.h"
#include "U08/U08PvEMonster.h"
#include "U08/U08PvEWorldSubsystem.h"
#include "U09/U09DungeonActors.h"
#include "U09/U09DungeonBoss.h"
#include "U09/U09DungeonWorldSubsystem.h"
#include "U09/U09PvPActors.h"
#include "U09/U09PvPMatchSubsystem.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "HAL/PlatformMisc.h"

DEFINE_LOG_CATEGORY_STATIC(LogU07Persistence, Log, All);

namespace
{
double CurrentUtcEpochSeconds()
{
    const FDateTime Now = FDateTime::UtcNow();
    return static_cast<double>(Now.ToUnixTimestamp()) + static_cast<double>(Now.GetMillisecond()) / 1000.0;
}

FString NormalizeBaseUrl(FString Url)
{
    Url.TrimStartAndEndInline();
    while (Url.EndsWith(TEXT("/"))) Url.LeftChopInline(1);
    return Url;
}
}

void UU07BackendSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    FString CmdUrl;
    if (FParse::Value(FCommandLine::Get(), TEXT("U07BackendUrl="), CmdUrl))
    {
        BackendBaseUrl = NormalizeBaseUrl(CmdUrl);
        bAutoShowAuthOnBoot = !BackendBaseUrl.IsEmpty() && !FParse::Param(FCommandLine::Get(), TEXT("U07NoAutoUI"));
    }

    FString CmdTargetSrv;
    if (FParse::Value(FCommandLine::Get(), TEXT("U07TargetServerId="), CmdTargetSrv) && !CmdTargetSrv.IsEmpty())
        TargetServerId = CmdTargetSrv;

    FString CmdSrvId;
    if (FParse::Value(FCommandLine::Get(), TEXT("U07ServerId="), CmdSrvId) && !CmdSrvId.IsEmpty())
        ServerInstanceId = CmdSrvId;
    else
    {
        const FString EnvSrvId = FPlatformMisc::GetEnvironmentVariable(TEXT("U07_SERVER_INSTANCE_ID"));
        if (!EnvSrvId.IsEmpty()) ServerInstanceId = EnvSrvId;
    }

    // Strict trust boundary: NEVER load server secrets into a client process.
    bServerAuthAllowed = IsRunningDedicatedServer() || FParse::Param(FCommandLine::Get(), TEXT("U07ServerAuth"));
    if (bServerAuthAllowed)
    {
        ServerKey = FPlatformMisc::GetEnvironmentVariable(TEXT("U07_SERVER_KEY"));
        TicketHmacSecret = FPlatformMisc::GetEnvironmentVariable(TEXT("U07_TICKET_HMAC_SECRET"));
    }

#if !UE_BUILD_SHIPPING
    FParse::Value(FCommandLine::Get(), TEXT("U07NetTestCommands="), NetTestCommandFile);
#endif

    if (IsBackendConfigured())
    {
        auto Info = MakeShared<FJsonObject>();
        Info->SetStringField(TEXT("event"), TEXT("SubsystemInitialized"));
        Info->SetStringField(TEXT("backend_url"), BackendBaseUrl);
        Info->SetBoolField(TEXT("dedicated_server"), IsRunningDedicatedServer());
        Info->SetBoolField(TEXT("server_persistence_enabled"), IsServerPersistenceEnabled());
        Info->SetStringField(TEXT("server_instance_id"), ServerInstanceId);
        EmitStructuredEvent(TEXT("U07_INIT"), Info);
    }
}

void UU07BackendSubsystem::Deinitialize()
{
    for (auto& Pair : ServerSessions)
    {
        if (Pair.Value.bHydrated && !Pair.Value.bReleaseSent)
        {
            Pair.Value.bReleaseSent = true;
            SendServerRelease(Pair.Value, TEXT("server_shutdown"));
        }
    }
    ServerSessions.Empty();
    ActiveSession.Reset();
    CachedCharacters.Empty();
    ServerKey.Empty();
    TicketHmacSecret.Empty();
    Super::Deinitialize();
}

void UU07BackendSubsystem::SetBackendBaseUrl(const FString& InUrl)
{
    BackendBaseUrl = NormalizeBaseUrl(InUrl);
}

void UU07BackendSubsystem::ConfigureLocalhostProxyBypassIfNeeded() const
{
    if (BackendBaseUrl.Contains(TEXT("127.0.0.1")) || BackendBaseUrl.Contains(TEXT("localhost")) || BackendBaseUrl.Contains(TEXT("[::1]")))
    {
        FPlatformMisc::SetEnvironmentVar(TEXT("NO_PROXY"), TEXT("127.0.0.1,localhost,::1"));
        FPlatformMisc::SetEnvironmentVar(TEXT("no_proxy"), TEXT("127.0.0.1,localhost,::1"));
        FHttpModule::Get().SetProxyAddress(TEXT(""));
    }
}

TArray<FString> UU07BackendSubsystem::CollectRedactionSecrets() const
{
    TArray<FString> Out;
    if (!ServerKey.IsEmpty()) Out.Add(ServerKey);
    if (!TicketHmacSecret.IsEmpty()) Out.Add(TicketHmacSecret);
    if (!ActiveSession.SessionToken.IsEmpty()) Out.Add(ActiveSession.SessionToken);
    return Out;
}

void UU07BackendSubsystem::EmitStructuredEvent(const TCHAR* Tag, const TSharedRef<FJsonObject>& Payload) const
{
    Payload->SetStringField(TEXT("utc"), FDateTime::UtcNow().ToIso8601());
    Payload->SetNumberField(TEXT("pid"), static_cast<double>(FPlatformProcess::GetCurrentProcessId()));
    const FString Raw = AnimeMMORPG::U07::SerializeJsonObject(Payload);
    const FString Safe = AnimeMMORPG::U07::RedactSecretsForLog(Raw, CollectRedactionSecrets());
    UE_LOG(LogU07Persistence, Display, TEXT("%s %s"), Tag, *Safe);
}

void UU07BackendSubsystem::SendHttpJsonRequest(
    const FString& Verb,
    const FString& Path,
    const TSharedPtr<FJsonObject>& BodyObj,
    bool bUseBearerAuth,
    bool bUseServerAuth,
    TFunction<void(bool, int32, const TSharedPtr<FJsonObject>&, const FU07ApiError&)> Callback)
{
    if (!IsBackendConfigured())
    {
        FU07ApiError Err;
        Err.Code = TEXT("ERR_BACKEND_NOT_CONFIGURED");
        Err.Message = TEXT("Chưa cấu hình địa chỉ Backend U07 (-U07BackendUrl=).");
        if (Callback) Callback(false, 0, nullptr, Err);
        return;
    }

    if (bUseServerAuth && !HasServerCredentials())
    {
        FU07ApiError Err;
        Err.HttpStatus = 403;
        Err.Code = TEXT("ERR_FORBIDDEN");
        Err.Message = TEXT("Client không được phép gọi API nội bộ máy chủ.");
        if (Callback) Callback(false, 403, nullptr, Err);
        return;
    }

    ConfigureLocalhostProxyBypassIfNeeded();

    FHttpRequestRef Req = FHttpModule::Get().CreateRequest();
    Req->SetURL(BackendBaseUrl + Path);
    Req->SetVerb(Verb);
    Req->SetHeader(TEXT("Accept"), TEXT("application/json"));
    Req->SetTimeout(10.0f);

    if (bUseBearerAuth && !ActiveSession.SessionToken.IsEmpty())
    {
        Req->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *ActiveSession.SessionToken));
    }
    if (bUseServerAuth)
    {
        Req->SetHeader(TEXT("X-Server-Key"), ServerKey);
        Req->SetHeader(TEXT("X-Server-Instance-Id"), ServerInstanceId);
    }

    if (BodyObj.IsValid())
    {
        Req->SetHeader(TEXT("Content-Type"), TEXT("application/json; charset=utf-8"));
        Req->SetContentAsString(AnimeMMORPG::U07::SerializeJsonObject(BodyObj.ToSharedRef()));
    }
    else if (Verb == TEXT("POST"))
    {
        Req->SetHeader(TEXT("Content-Type"), TEXT("application/json; charset=utf-8"));
        Req->SetContentAsString(TEXT("{}"));
    }

    TWeakObjectPtr<UU07BackendSubsystem> WeakThis(this);
    Req->OnProcessRequestComplete().BindLambda(
        [WeakThis, Cb = MoveTemp(Callback)](FHttpRequestPtr /*Request*/, FHttpResponsePtr Response, bool bConnected) mutable
        {
            if (!WeakThis.IsValid()) return;
            const int32 Status = (bConnected && Response.IsValid()) ? Response->GetResponseCode() : 0;
            const FString Body = (bConnected && Response.IsValid()) ? Response->GetContentAsString() : FString();
            TSharedPtr<FJsonObject> Data;
            FU07ApiError Err;
            const bool bOk = AnimeMMORPG::U07::ParseApiEnvelope(Status, Body, Data, Err);
            if (Cb) Cb(bOk, Status, Data, Err);
        });
    Req->ProcessRequest();
}

// =========================================================================
// Public Client API (/api/v1/*)
// =========================================================================

void UU07BackendSubsystem::CheckHealth(TFunction<void(bool, int32, int32, const FU07ApiError&)> Callback)
{
    SendHttpJsonRequest(TEXT("GET"), TEXT("/api/v1/health"), nullptr, false, false,
        [Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            int32 SchemaVer = 0, ManifestVer = 0;
            if (bOk && Data.IsValid())
            {
                Data->TryGetNumberField(TEXT("schema_version"), SchemaVer);
                Data->TryGetNumberField(TEXT("manifest_version"), ManifestVer);
            }
            if (Cb) Cb(bOk, SchemaVer, ManifestVer, Err);
        });
}

void UU07BackendSubsystem::RegisterWithInvite(
    const FString& InviteCode,
    const FString& Username,
    const FString& Password,
    TFunction<void(bool, const FU07AccountSession&, const FU07ApiError&)> Callback)
{
    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("invite_code"), InviteCode);
    Body->SetStringField(TEXT("username"), Username);
    Body->SetStringField(TEXT("password"), Password);
    Body->SetStringField(TEXT("client_version"), TEXT("U07-B"));

    TWeakObjectPtr<UU07BackendSubsystem> WeakThis(this);
    SendHttpJsonRequest(TEXT("POST"), TEXT("/api/v1/auth/register"), Body, false, false,
        [WeakThis, Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            FU07AccountSession Sess;
            if (bOk && Data.IsValid())
            {
                Data->TryGetStringField(TEXT("account_id"), Sess.AccountId);
                Data->TryGetStringField(TEXT("username"), Sess.Username);
                Data->TryGetStringField(TEXT("session_id"), Sess.SessionId);
                Data->TryGetStringField(TEXT("session_token"), Sess.SessionToken);
                Data->TryGetStringField(TEXT("expires_at_utc"), Sess.ExpiresAtUtc);
            }
            if (WeakThis.IsValid())
            {
                if (bOk && Sess.IsValid())
                {
                    WeakThis->ActiveSession = Sess;
                    WeakThis->CachedCharacters.Empty();
                    WeakThis->LastClientNotice = FString::Printf(TEXT("Đăng ký thành công: %s"), *Sess.Username);
                    auto Ev = MakeShared<FJsonObject>();
                    Ev->SetStringField(TEXT("event"), TEXT("RegisterSucceeded"));
                    Ev->SetStringField(TEXT("account_id"), Sess.AccountId);
                    Ev->SetStringField(TEXT("username"), Sess.Username);
                    WeakThis->EmitStructuredEvent(TEXT("U07_CLIENT_EVENT"), Ev);
                }
                else
                {
                    WeakThis->LastClientNotice = Err.ToDisplayString();
                    auto Ev = MakeShared<FJsonObject>();
                    Ev->SetStringField(TEXT("event"), TEXT("RegisterFailed"));
                    Ev->SetStringField(TEXT("code"), Err.Code);
                    WeakThis->EmitStructuredEvent(TEXT("U07_CLIENT_EVENT"), Ev);
                }
                WeakThis->OnSessionStateChanged.Broadcast();
            }
            if (Cb) Cb(bOk && Sess.IsValid(), Sess, Err);
        });
}

void UU07BackendSubsystem::Login(
    const FString& Username,
    const FString& Password,
    TFunction<void(bool, const FU07AccountSession&, const FU07ApiError&)> Callback)
{
    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("username"), Username);
    Body->SetStringField(TEXT("password"), Password);
    Body->SetStringField(TEXT("client_version"), TEXT("U07-B"));

    TWeakObjectPtr<UU07BackendSubsystem> WeakThis(this);
    SendHttpJsonRequest(TEXT("POST"), TEXT("/api/v1/auth/login"), Body, false, false,
        [WeakThis, Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            FU07AccountSession Sess;
            if (bOk && Data.IsValid())
            {
                Data->TryGetStringField(TEXT("account_id"), Sess.AccountId);
                Data->TryGetStringField(TEXT("username"), Sess.Username);
                Data->TryGetStringField(TEXT("session_id"), Sess.SessionId);
                Data->TryGetStringField(TEXT("session_token"), Sess.SessionToken);
                Data->TryGetStringField(TEXT("expires_at_utc"), Sess.ExpiresAtUtc);
            }
            if (WeakThis.IsValid())
            {
                if (bOk && Sess.IsValid())
                {
                    WeakThis->ActiveSession = Sess;
                    WeakThis->CachedCharacters.Empty();
                    WeakThis->LastClientNotice = FString::Printf(TEXT("Đăng nhập thành công: %s"), *Sess.Username);
                    auto Ev = MakeShared<FJsonObject>();
                    Ev->SetStringField(TEXT("event"), TEXT("LoginSucceeded"));
                    Ev->SetStringField(TEXT("account_id"), Sess.AccountId);
                    Ev->SetStringField(TEXT("username"), Sess.Username);
                    WeakThis->EmitStructuredEvent(TEXT("U07_CLIENT_EVENT"), Ev);
                }
                else
                {
                    WeakThis->LastClientNotice = Err.ToDisplayString();
                    auto Ev = MakeShared<FJsonObject>();
                    Ev->SetStringField(TEXT("event"), TEXT("LoginFailed"));
                    Ev->SetStringField(TEXT("code"), Err.Code);
                    WeakThis->EmitStructuredEvent(TEXT("U07_CLIENT_EVENT"), Ev);
                }
                WeakThis->OnSessionStateChanged.Broadcast();
            }
            if (Cb) Cb(bOk && Sess.IsValid(), Sess, Err);
        });
}

void UU07BackendSubsystem::Logout(TFunction<void(bool, const FU07ApiError&)> Callback)
{
    if (!ActiveSession.IsValid())
    {
        if (Callback) Callback(true, FU07ApiError{});
        return;
    }
    TWeakObjectPtr<UU07BackendSubsystem> WeakThis(this);
    SendHttpJsonRequest(TEXT("POST"), TEXT("/api/v1/auth/logout"), MakeShared<FJsonObject>(), true, false,
        [WeakThis, Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>&, const FU07ApiError& Err)
        {
            if (WeakThis.IsValid())
            {
                WeakThis->ActiveSession.Reset();
                WeakThis->CachedCharacters.Empty();
                WeakThis->LastClientNotice = TEXT("Đã đăng xuất khỏi tài khoản.");
                auto Ev = MakeShared<FJsonObject>();
                Ev->SetStringField(TEXT("event"), TEXT("LogoutCompleted"));
                Ev->SetBoolField(TEXT("ok"), bOk);
                WeakThis->EmitStructuredEvent(TEXT("U07_CLIENT_EVENT"), Ev);
                WeakThis->OnSessionStateChanged.Broadcast();
            }
            if (Cb) Cb(bOk, Err);
        });
}

void UU07BackendSubsystem::FetchCharacters(TFunction<void(bool, const TArray<FU07CharacterSnapshot>&, const FU07ApiError&)> Callback)
{
    TWeakObjectPtr<UU07BackendSubsystem> WeakThis(this);
    SendHttpJsonRequest(TEXT("GET"), TEXT("/api/v1/characters"), nullptr, true, false,
        [WeakThis, Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            TArray<FU07CharacterSnapshot> List;
            if (bOk && Data.IsValid())
            {
                const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
                if (Data->TryGetArrayField(TEXT("characters"), Arr) && Arr)
                {
                    for (const auto& Val : *Arr)
                    {
                        const TSharedPtr<FJsonObject>* CObj = nullptr;
                        FU07CharacterSnapshot Snap;
                        if (Val.IsValid() && Val->TryGetObject(CObj) && CObj && AnimeMMORPG::U07::CharacterSnapshotFromJsonObject(*CObj, Snap))
                            List.Add(MoveTemp(Snap));
                    }
                }
            }
            if (WeakThis.IsValid())
            {
                if (bOk) WeakThis->CachedCharacters = List;
                else WeakThis->LastClientNotice = Err.ToDisplayString();
                WeakThis->OnSessionStateChanged.Broadcast();
            }
            if (Cb) Cb(bOk, List, Err);
        });
}

void UU07BackendSubsystem::CreateCharacter(
    const FString& Name,
    AnimeMMORPG::U06::EProfession Profession,
    const FU07AppearanceSpec& Appearance,
    TFunction<void(bool, const FU07CharacterSnapshot&, const FU07ApiError&)> Callback)
{
    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("name"), Name);
    Body->SetNumberField(TEXT("profession"), static_cast<int32>(Profession));
    Body->SetObjectField(TEXT("appearance"), AnimeMMORPG::U07::AppearanceToJsonObject(Appearance));

    TWeakObjectPtr<UU07BackendSubsystem> WeakThis(this);
    SendHttpJsonRequest(TEXT("POST"), TEXT("/api/v1/characters"), Body, true, false,
        [WeakThis, Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            FU07CharacterSnapshot Snap;
            bool bParsed = false;
            if (bOk && Data.IsValid())
            {
                const TSharedPtr<FJsonObject>* CObj = nullptr;
                if (Data->TryGetObjectField(TEXT("character"), CObj) && CObj)
                    bParsed = AnimeMMORPG::U07::CharacterSnapshotFromJsonObject(*CObj, Snap);
            }
            if (WeakThis.IsValid())
            {
                if (bOk && bParsed)
                {
                    WeakThis->CachedCharacters.Add(Snap);
                    WeakThis->LastClientNotice = FString::Printf(TEXT("Đã tạo nhân vật %s."), *Snap.Name);
                    auto Ev = MakeShared<FJsonObject>();
                    Ev->SetStringField(TEXT("event"), TEXT("CharacterCreated"));
                    Ev->SetStringField(TEXT("character_id"), Snap.CharacterId);
                    Ev->SetStringField(TEXT("name"), Snap.Name);
                    Ev->SetNumberField(TEXT("profession"), Snap.Profession);
                    Ev->SetObjectField(TEXT("appearance"), AnimeMMORPG::U07::AppearanceToJsonObject(Snap.Appearance));
                    WeakThis->EmitStructuredEvent(TEXT("U07_CLIENT_EVENT"), Ev);
                }
                else
                {
                    WeakThis->LastClientNotice = Err.ToDisplayString();
                    auto Ev = MakeShared<FJsonObject>();
                    Ev->SetStringField(TEXT("event"), TEXT("CharacterCreateFailed"));
                    Ev->SetStringField(TEXT("code"), Err.Code);
                    WeakThis->EmitStructuredEvent(TEXT("U07_CLIENT_EVENT"), Ev);
                }
                WeakThis->OnSessionStateChanged.Broadcast();
            }
            if (Cb) Cb(bOk && bParsed, Snap, Err);
        });
}

void UU07BackendSubsystem::DeleteCharacter(const FString& CharacterId, TFunction<void(bool, const FU07ApiError&)> Callback)
{
    TWeakObjectPtr<UU07BackendSubsystem> WeakThis(this);
    SendHttpJsonRequest(TEXT("DELETE"), FString::Printf(TEXT("/api/v1/characters/%s"), *CharacterId), nullptr, true, false,
        [WeakThis, CharacterId, Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>&, const FU07ApiError& Err)
        {
            if (WeakThis.IsValid())
            {
                if (bOk)
                {
                    WeakThis->CachedCharacters.RemoveAll([&](const FU07CharacterSnapshot& S) { return S.CharacterId == CharacterId; });
                    WeakThis->LastClientNotice = TEXT("Đã xóa nhân vật.");
                }
                else WeakThis->LastClientNotice = Err.ToDisplayString();
                WeakThis->OnSessionStateChanged.Broadcast();
            }
            if (Cb) Cb(bOk, Err);
        });
}

void UU07BackendSubsystem::RequestJoinTicket(
    const FString& CharacterId,
    const FString& InTargetServerId,
    TFunction<void(bool, const FU07JoinTicketResponse&, const FU07ApiError&)> Callback,
    const FString& RequestedInstanceId)
{
    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("target_server_id"), InTargetServerId.IsEmpty() ? TargetServerId : InTargetServerId);
    if (!RequestedInstanceId.IsEmpty())
    {
        Body->SetStringField(TEXT("requested_instance_id"), RequestedInstanceId);
    }

    TWeakObjectPtr<UU07BackendSubsystem> WeakThis(this);
    SendHttpJsonRequest(TEXT("POST"), FString::Printf(TEXT("/api/v1/characters/%s/join-ticket"), *CharacterId), Body, true, false,
        [WeakThis, CharacterId, Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            FU07JoinTicketResponse Resp;
            if (bOk && Data.IsValid())
            {
                Data->TryGetStringField(TEXT("ticket"), Resp.Ticket);
                Data->TryGetStringField(TEXT("jti"), Resp.Jti);
                Data->TryGetStringField(TEXT("expires_at_utc"), Resp.ExpiresAtUtc);
                Data->TryGetStringField(TEXT("server_address"), Resp.ServerAddress);
                Data->TryGetStringField(TEXT("target_server_id"), Resp.TargetServerId);
                Data->TryGetStringField(TEXT("instance_id"), Resp.InstanceId);
                Data->TryGetStringField(TEXT("party_id"), Resp.PartyId);
                Data->TryGetStringField(TEXT("mode"), Resp.InstanceMode);
            }
            const bool bGood = bOk && !Resp.Ticket.IsEmpty() && !Resp.ServerAddress.IsEmpty();
            if (WeakThis.IsValid())
            {
                if (bGood)
                {
                    auto Ev = MakeShared<FJsonObject>();
                    Ev->SetStringField(TEXT("event"), TEXT("JoinTicketIssued"));
                    Ev->SetStringField(TEXT("character_id"), CharacterId);
                    Ev->SetStringField(TEXT("jti"), Resp.Jti);
                    Ev->SetStringField(TEXT("server_address"), Resp.ServerAddress);
                    WeakThis->EmitStructuredEvent(TEXT("U07_CLIENT_EVENT"), Ev);
                }
                else
                {
                    WeakThis->LastClientNotice = Err.ToDisplayString();
                    auto Ev = MakeShared<FJsonObject>();
                    Ev->SetStringField(TEXT("event"), TEXT("JoinTicketRejected"));
                    Ev->SetStringField(TEXT("character_id"), CharacterId);
                    Ev->SetStringField(TEXT("code"), Err.Code);
                    WeakThis->EmitStructuredEvent(TEXT("U07_CLIENT_EVENT"), Ev);
                    WeakThis->OnSessionStateChanged.Broadcast();
                }
            }
            if (Cb) Cb(bGood, Resp, Err);
        });
}

bool UU07BackendSubsystem::TravelToServerWithTicket(APlayerController* PC, const FString& ServerAddress, const FString& Ticket)
{
    if (!PC || ServerAddress.IsEmpty() || Ticket.IsEmpty()) return false;
    const FString Url = FString::Printf(TEXT("%s?JoinTicket=%s"), *ServerAddress, *Ticket);
    auto Ev = MakeShared<FJsonObject>();
    Ev->SetStringField(TEXT("event"), TEXT("ClientTravelStarted"));
    Ev->SetStringField(TEXT("server_address"), ServerAddress);
    EmitStructuredEvent(TEXT("U07_CLIENT_EVENT"), Ev);
    PC->ClientTravel(Url, ETravelType::TRAVEL_Absolute);
    return true;
}

namespace
{
void ParseU09PartyObject(const TSharedPtr<FJsonObject>& Obj, FU09PartySnapshot& Out)
{
    Out = FU09PartySnapshot{};
    if (!Obj.IsValid()) return;
    Obj->TryGetStringField(TEXT("party_id"), Out.PartyId);
    Obj->TryGetStringField(TEXT("leader_character_id"), Out.LeaderCharacterId);
    Obj->TryGetNumberField(TEXT("max_size"), Out.MaxSize);
    const TArray<TSharedPtr<FJsonValue>>* MembersArr = nullptr;
    if (Obj->TryGetArrayField(TEXT("members"), MembersArr) && MembersArr)
    {
        for (const auto& Val : *MembersArr)
        {
            const TSharedPtr<FJsonObject>* MObj = nullptr;
            if (!Val.IsValid() || !Val->TryGetObject(MObj) || !MObj) continue;
            FU09PartyMemberInfo M;
            (*MObj)->TryGetStringField(TEXT("character_id"), M.CharacterId);
            (*MObj)->TryGetStringField(TEXT("name"), M.Name);
            int32 Prof = 0;
            (*MObj)->TryGetNumberField(TEXT("profession"), Prof);
            M.Profession = static_cast<uint8>(Prof);
            M.bIsLeader = (M.CharacterId == Out.LeaderCharacterId);
            Out.Members.Add(MoveTemp(M));
        }
    }
}

void ParseU09InstanceObject(const TSharedPtr<FJsonObject>& Obj, FU09InstanceAssignment& Out, TArray<FString>* OutMembers = nullptr)
{
    Out = FU09InstanceAssignment{};
    if (!Obj.IsValid()) return;
    Obj->TryGetStringField(TEXT("instance_id"), Out.InstanceId);
    Obj->TryGetStringField(TEXT("mode"), Out.Mode);
    Obj->TryGetStringField(TEXT("party_id"), Out.PartyId);
    Obj->TryGetStringField(TEXT("server_id"), Out.ServerId);
    Obj->TryGetStringField(TEXT("server_address"), Out.ServerAddress);
    Obj->TryGetStringField(TEXT("state"), Out.State);
    Out.bHasAssignment = !Out.InstanceId.IsEmpty();
    if (OutMembers)
    {
        OutMembers->Empty();
        const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
        if (Obj->TryGetArrayField(TEXT("member_character_ids"), Arr) && Arr)
        {
            for (const auto& Val : *Arr)
            {
                FString Cid;
                if (Val.IsValid() && Val->TryGetString(Cid) && !Cid.IsEmpty()) OutMembers->Add(Cid);
            }
        }
    }
}
} // namespace

void UU07BackendSubsystem::PartyCreate(const FString& CharacterId, TFunction<void(bool, const FU09PartySnapshot&, const FU07ApiError&)> Callback)
{
    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("character_id"), CharacterId);
    SendHttpJsonRequest(TEXT("POST"), TEXT("/api/v1/party/create"), Body, true, false,
        [Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            FU09PartySnapshot Snap;
            if (bOk && Data.IsValid())
            {
                const TSharedPtr<FJsonObject>* PObj = nullptr;
                if (Data->TryGetObjectField(TEXT("party"), PObj) && PObj) ParseU09PartyObject(*PObj, Snap);
            }
            if (Cb) Cb(bOk, Snap, Err);
        });
}

void UU07BackendSubsystem::PartyInvite(const FString& CharacterId, const FString& TargetCharacterName, TFunction<void(bool, const FU09PartyInviteInfo&, const FU07ApiError&)> Callback)
{
    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("character_id"), CharacterId);
    Body->SetStringField(TEXT("target_character_name"), TargetCharacterName);
    SendHttpJsonRequest(TEXT("POST"), TEXT("/api/v1/party/invite"), Body, true, false,
        [Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            FU09PartyInviteInfo Inv;
            if (bOk && Data.IsValid())
            {
                const TSharedPtr<FJsonObject>* IObj = nullptr;
                if (Data->TryGetObjectField(TEXT("invite"), IObj) && IObj)
                {
                    (*IObj)->TryGetStringField(TEXT("invite_id"), Inv.InviteId);
                    (*IObj)->TryGetStringField(TEXT("party_id"), Inv.PartyId);
                    (*IObj)->TryGetStringField(TEXT("from_character_id"), Inv.FromCharacterId);
                    (*IObj)->TryGetStringField(TEXT("from_name"), Inv.FromName);
                    (*IObj)->TryGetStringField(TEXT("expires_at_utc"), Inv.ExpiresAtUtc);
                }
            }
            if (Cb) Cb(bOk, Inv, Err);
        });
}

void UU07BackendSubsystem::PartyRespond(const FString& CharacterId, const FString& InviteId, bool bAccept, TFunction<void(bool, const FU09PartySnapshot&, const FU07ApiError&)> Callback)
{
    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("character_id"), CharacterId);
    Body->SetStringField(TEXT("invite_id"), InviteId);
    Body->SetBoolField(TEXT("accept"), bAccept);
    SendHttpJsonRequest(TEXT("POST"), TEXT("/api/v1/party/respond"), Body, true, false,
        [Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            FU09PartySnapshot Snap;
            if (bOk && Data.IsValid())
            {
                const TSharedPtr<FJsonObject>* PObj = nullptr;
                if (Data->TryGetObjectField(TEXT("party"), PObj) && PObj) ParseU09PartyObject(*PObj, Snap);
            }
            if (Cb) Cb(bOk, Snap, Err);
        });
}

void UU07BackendSubsystem::PartyLeave(const FString& CharacterId, TFunction<void(bool, const FU09PartySnapshot&, const FU07ApiError&)> Callback)
{
    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("character_id"), CharacterId);
    SendHttpJsonRequest(TEXT("POST"), TEXT("/api/v1/party/leave"), Body, true, false,
        [Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            FU09PartySnapshot Snap;
            if (bOk && Data.IsValid())
            {
                const TSharedPtr<FJsonObject>* PObj = nullptr;
                if (Data->TryGetObjectField(TEXT("party"), PObj) && PObj) ParseU09PartyObject(*PObj, Snap);
            }
            if (Cb) Cb(bOk, Snap, Err);
        });
}

void UU07BackendSubsystem::PartyKick(const FString& CharacterId, const FString& TargetCharacterId, TFunction<void(bool, const FU09PartySnapshot&, const FU07ApiError&)> Callback)
{
    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("character_id"), CharacterId);
    Body->SetStringField(TEXT("target_character_id"), TargetCharacterId);
    SendHttpJsonRequest(TEXT("POST"), TEXT("/api/v1/party/kick"), Body, true, false,
        [Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            FU09PartySnapshot Snap;
            if (bOk && Data.IsValid())
            {
                const TSharedPtr<FJsonObject>* PObj = nullptr;
                if (Data->TryGetObjectField(TEXT("party"), PObj) && PObj) ParseU09PartyObject(*PObj, Snap);
            }
            if (Cb) Cb(bOk, Snap, Err);
        });
}

void UU07BackendSubsystem::PartyDisband(const FString& CharacterId, TFunction<void(bool, const FU07ApiError&)> Callback)
{
    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("character_id"), CharacterId);
    SendHttpJsonRequest(TEXT("POST"), TEXT("/api/v1/party/disband"), Body, true, false,
        [Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>&, const FU07ApiError& Err)
        {
            if (Cb) Cb(bOk, Err);
        });
}

void UU07BackendSubsystem::FetchPartyMe(const FString& CharacterId, TFunction<void(bool, const FU09PartySnapshot&, const FU09InstanceAssignment&, const FU07ApiError&)> Callback)
{
    SendHttpJsonRequest(TEXT("GET"), FString::Printf(TEXT("/api/v1/party/me?character_id=%s"), *CharacterId), nullptr, true, false,
        [Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            FU09PartySnapshot Snap;
            FU09InstanceAssignment Assign;
            if (bOk && Data.IsValid())
            {
                const TSharedPtr<FJsonObject>* PObj = nullptr;
                if (Data->TryGetObjectField(TEXT("party"), PObj) && PObj) ParseU09PartyObject(*PObj, Snap);
                const TArray<TSharedPtr<FJsonValue>>* InvArr = nullptr;
                if (Data->TryGetArrayField(TEXT("pending_invites_received"), InvArr) && InvArr)
                {
                    for (const auto& Val : *InvArr)
                    {
                        const TSharedPtr<FJsonObject>* IObj = nullptr;
                        if (!Val.IsValid() || !Val->TryGetObject(IObj) || !IObj) continue;
                        FU09PartyInviteInfo Inv;
                        (*IObj)->TryGetStringField(TEXT("invite_id"), Inv.InviteId);
                        (*IObj)->TryGetStringField(TEXT("party_id"), Inv.PartyId);
                        (*IObj)->TryGetStringField(TEXT("from_character_id"), Inv.FromCharacterId);
                        (*IObj)->TryGetStringField(TEXT("from_name"), Inv.FromName);
                        (*IObj)->TryGetStringField(TEXT("expires_at_utc"), Inv.ExpiresAtUtc);
                        Snap.PendingInvites.Add(MoveTemp(Inv));
                    }
                }
                const TSharedPtr<FJsonObject>* AObj = nullptr;
                if (Data->TryGetObjectField(TEXT("active_instance"), AObj) && AObj) ParseU09InstanceObject(*AObj, Assign);
            }
            if (Cb) Cb(bOk, Snap, Assign, Err);
        });
}

void UU07BackendSubsystem::StartDungeonInstance(const FString& CharacterId, EU09DungeonMode Mode, TFunction<void(bool, const FU09InstanceAssignment&, const FU07ApiError&)> Callback)
{
    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("character_id"), CharacterId);
    Body->SetStringField(TEXT("mode"), Mode == EU09DungeonMode::StorySolo ? TEXT("story_solo") : TEXT("group4"));
    SendHttpJsonRequest(TEXT("POST"), TEXT("/api/v1/instances/dungeon/start"), Body, true, false,
        [Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            FU09InstanceAssignment Assign;
            if (bOk && Data.IsValid())
            {
                const TSharedPtr<FJsonObject>* IObj = nullptr;
                if (Data->TryGetObjectField(TEXT("instance"), IObj) && IObj) ParseU09InstanceObject(*IObj, Assign);
            }
            if (Cb) Cb(bOk && Assign.bHasAssignment, Assign, Err);
        });
}

void UU07BackendSubsystem::PvPQueueJoin(const FString& CharacterId, TFunction<void(bool, const FU09PvPQueueStatus&, const FU07ApiError&)> Callback)
{
    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("character_id"), CharacterId);
    SendHttpJsonRequest(TEXT("POST"), TEXT("/api/v1/pvp/queue/join"), Body, true, false,
        [Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            FU09PvPQueueStatus Q;
            if (bOk && Data.IsValid())
            {
                Data->TryGetStringField(TEXT("status"), Q.Status);
                Data->TryGetNumberField(TEXT("queue_position"), Q.QueuePosition);
                const TSharedPtr<FJsonObject>* IObj = nullptr;
                if (Data->TryGetObjectField(TEXT("instance"), IObj) && IObj)
                {
                    (*IObj)->TryGetStringField(TEXT("instance_id"), Q.InstanceId);
                    (*IObj)->TryGetStringField(TEXT("server_address"), Q.ServerAddress);
                    (*IObj)->TryGetStringField(TEXT("server_id"), Q.TargetServerId);
                }
            }
            if (Cb) Cb(bOk, Q, Err);
        });
}

void UU07BackendSubsystem::PvPQueueLeave(const FString& CharacterId, TFunction<void(bool, const FU07ApiError&)> Callback)
{
    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("character_id"), CharacterId);
    SendHttpJsonRequest(TEXT("POST"), TEXT("/api/v1/pvp/queue/leave"), Body, true, false,
        [Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>&, const FU07ApiError& Err)
        {
            if (Cb) Cb(bOk, Err);
        });
}

void UU07BackendSubsystem::FetchPvPQueueStatus(const FString& CharacterId, TFunction<void(bool, const FU09PvPQueueStatus&, const FU07ApiError&)> Callback)
{
    SendHttpJsonRequest(TEXT("GET"), FString::Printf(TEXT("/api/v1/pvp/queue/status?character_id=%s"), *CharacterId), nullptr, true, false,
        [Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            FU09PvPQueueStatus Q;
            if (bOk && Data.IsValid())
            {
                Data->TryGetStringField(TEXT("status"), Q.Status);
                Data->TryGetNumberField(TEXT("queue_position"), Q.QueuePosition);
                Data->TryGetStringField(TEXT("instance_id"), Q.InstanceId);
                Data->TryGetStringField(TEXT("server_address"), Q.ServerAddress);
                Data->TryGetStringField(TEXT("target_server_id"), Q.TargetServerId);
            }
            if (Cb) Cb(bOk, Q, Err);
        });
}

void UU07BackendSubsystem::FetchActiveAssignment(const FString& CharacterId, TFunction<void(bool, const FU09InstanceAssignment&, const FU07ApiError&)> Callback)
{
    SendHttpJsonRequest(TEXT("GET"), FString::Printf(TEXT("/api/v1/characters/%s/active-assignment"), *CharacterId), nullptr, true, false,
        [Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            FU09InstanceAssignment Assign;
            if (bOk && Data.IsValid())
            {
                const TSharedPtr<FJsonObject>* AObj = nullptr;
                if (Data->TryGetObjectField(TEXT("assignment"), AObj) && AObj) ParseU09InstanceObject(*AObj, Assign);
            }
            if (Cb) Cb(bOk, Assign, Err);
        });
}

void UU07BackendSubsystem::RegisterServerInstance(
    const FString& Address,
    const FString& Role,
    int32 Capacity,
    const TArray<FString>& ActiveInstanceIds,
    TFunction<void(bool, const FU07ApiError&)> Callback)
{
    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("server_address"), Address);
    Body->SetStringField(TEXT("role"), Role);
    Body->SetNumberField(TEXT("capacity"), Capacity);
    TArray<TSharedPtr<FJsonValue>> Arr;
    for (const FString& Id : ActiveInstanceIds) Arr.Add(MakeShared<FJsonValueString>(Id));
    Body->SetArrayField(TEXT("active_instance_ids"), Arr);
    SendHttpJsonRequest(TEXT("POST"), TEXT("/internal/v1/servers/register"), Body, false, true,
        [Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>&, const FU07ApiError& Err)
        {
            if (Cb) Cb(bOk, Err);
        });
}

void UU07BackendSubsystem::FetchInstanceRoster(
    const FString& InstanceId,
    TFunction<void(bool, const FU09InstanceAssignment&, const TArray<FString>&, const FU07ApiError&)> Callback)
{
    SendHttpJsonRequest(TEXT("GET"), FString::Printf(TEXT("/internal/v1/instances/%s"), *InstanceId), nullptr, false, true,
        [Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            FU09InstanceAssignment Assign;
            TArray<FString> Members;
            if (bOk && Data.IsValid())
            {
                const TSharedPtr<FJsonObject>* IObj = nullptr;
                if (Data->TryGetObjectField(TEXT("instance"), IObj) && IObj) ParseU09InstanceObject(*IObj, Assign, &Members);
            }
            if (Cb) Cb(bOk && Assign.bHasAssignment, Assign, Members, Err);
        });
}

void UU07BackendSubsystem::ReportInstanceState(
    const FString& InstanceId,
    const FString& State,
    const TSharedPtr<FJsonObject>& SummaryObj,
    TOptional<bool> bBossCombat,
    TFunction<void(bool, const FU07ApiError&)> Callback)
{
    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("state"), State);
    if (SummaryObj.IsValid()) Body->SetObjectField(TEXT("summary"), SummaryObj);
    if (bBossCombat.IsSet()) Body->SetBoolField(TEXT("boss_combat"), bBossCombat.GetValue());
    SendHttpJsonRequest(TEXT("POST"), FString::Printf(TEXT("/internal/v1/instances/%s/state"), *InstanceId), Body, false, true,
        [Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>&, const FU07ApiError& Err)
        {
            if (Cb) Cb(bOk, Err);
        });
}

void UU07BackendSubsystem::ReportInstanceMemberEvent(
    const FString& InstanceId,
    const FString& CharacterId,
    const FString& EventName,
    double GraceSeconds,
    TFunction<void(bool, const FU07ApiError&)> Callback)
{
    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("character_id"), CharacterId);
    Body->SetStringField(TEXT("event"), EventName);
    Body->SetNumberField(TEXT("grace_seconds"), GraceSeconds);
    SendHttpJsonRequest(TEXT("POST"), FString::Printf(TEXT("/internal/v1/instances/%s/member-event"), *InstanceId), Body, false, true,
        [Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>&, const FU07ApiError& Err)
        {
            if (Cb) Cb(bOk, Err);
        });
}

// =========================================================================
// Internal Game Server API (/internal/v1/*) & Authoritative Lease Lifecycle
// =========================================================================

bool UU07BackendSubsystem::VerifyJoinTicketOffline(const FString& Ticket, FU07JoinTicketPayload& OutPayload, FU07ApiError& OutError) const
{
    return AnimeMMORPG::U07::VerifyJoinTicket(
        Ticket,
        TicketHmacSecret,
        ServerInstanceId,
        CurrentUtcEpochSeconds(),
        2.0,
        OutPayload,
        OutError);
}

void UU07BackendSubsystem::HandleServerPreLogin(const FString& Options, FString& InOutErrorMessage) const
{
    if (!IsServerPersistenceEnabled() || !InOutErrorMessage.IsEmpty()) return;

    const FString Ticket = UGameplayStatics::ParseOption(Options, TEXT("JoinTicket"));
    FU07JoinTicketPayload Payload;
    FU07ApiError Err;
    if (!VerifyJoinTicketOffline(Ticket, Payload, Err))
    {
        InOutErrorMessage = Err.ToDisplayString();
        auto Ev = MakeShared<FJsonObject>();
        Ev->SetStringField(TEXT("event"), TEXT("PreLoginRejected"));
        Ev->SetStringField(TEXT("code"), Err.Code);
        EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
    }
}

bool UU07BackendSubsystem::RegisterServerPendingLogin(APlayerController* PC, const FString& Options)
{
    if (!IsServerPersistenceEnabled() || !PC) return false;

    const FString Ticket = UGameplayStatics::ParseOption(Options, TEXT("JoinTicket"));
    FU07JoinTicketPayload Payload;
    FU07ApiError Err;
    if (!VerifyJoinTicketOffline(Ticket, Payload, Err)) return false;

    FU07ServerPlayerSession Session;
    Session.Ticket = Payload;
    Session.bPendingHydration = true;
    Session.bHydrated = false;
    Session.bReleaseSent = false;
    ServerSessions.Add(PC, MoveTemp(Session));
    return true;
}

bool UU07BackendSubsystem::IsControllerPendingHydration(const AController* Controller) const
{
    if (!IsServerPersistenceEnabled() || !Controller) return false;
    if (const FU07ServerPlayerSession* Found = ServerSessions.Find(const_cast<AController*>(Controller)))
        return Found->bPendingHydration;
    return false;
}

bool UU07BackendSubsystem::HasHydratedSession(const AController* Controller) const
{
    if (!Controller) return false;
    if (const FU07ServerPlayerSession* Found = ServerSessions.Find(const_cast<AController*>(Controller)))
        return Found->bHydrated;
    return false;
}

const FU07ServerPlayerSession* UU07BackendSubsystem::FindServerSession(const AController* Controller) const
{
    if (!Controller) return nullptr;
    return ServerSessions.Find(const_cast<AController*>(Controller));
}

FU07ServerPlayerSession* UU07BackendSubsystem::FindMutableServerSession(AController* Controller)
{
    if (!Controller) return nullptr;
    return ServerSessions.Find(Controller);
}

void UU07BackendSubsystem::ApplyReceiptToServerSession(APlayerController* PC, const FU07TransactionReceipt& Receipt, bool bKeepHealthRatio)
{
    if (!PC) return;
    FU07ServerPlayerSession* S = ServerSessions.Find(PC);
    if (!S) return;
    if (Receipt.StateVersion < S->Snapshot.StateVersion) return;

    S->Snapshot.StateVersion = Receipt.StateVersion;
    S->Snapshot.BuildRevision = Receipt.BuildRevision;
    S->Snapshot.Level = Receipt.Level;
    S->Snapshot.XP = Receipt.XP;
    S->Snapshot.SkillPointsUnspent = Receipt.SkillPointsUnspent;
    S->Snapshot.Wallets = Receipt.Wallets;
    if (Receipt.bHasSkillRanks) S->Snapshot.SkillRanks = Receipt.SkillRanks;
    if (Receipt.bHasRespawn)
    {
        S->Snapshot.RespawnMap = Receipt.RespawnMap;
        S->Snapshot.RespawnAnchorId = Receipt.RespawnAnchorId;
        S->Snapshot.bHasLastSafePos = Receipt.bHasLastSafePos;
        S->Snapshot.LastSafePosCm = Receipt.LastSafePosCm;
        S->Snapshot.LastSafeYaw = Receipt.LastSafeYaw;
    }
    if (Receipt.bHasItems) S->Snapshot.Items = Receipt.Items;
    if (Receipt.bHasQuests) S->Snapshot.Quests = Receipt.Quests;
    S->HighestCommittedBuildRevision = FMath::Max(S->HighestCommittedBuildRevision, Receipt.BuildRevision);

    if (auto* Pawn = Cast<AU01Character>(PC->GetPawn()))
    {
        Pawn->SetU07CharacterIdentity(S->Snapshot.ToRepIdentity());
        if (Pawn->Progress)
            Pawn->Progress->HydrateFromSnapshot(S->Snapshot, Pawn->Progress->GetSummary().bPvEMode, bKeepHealthRatio);
    }
}

void UU07BackendSubsystem::BeginServerClaimForPlayer(AU03EncounterGameMode* GameMode, APlayerController* NewPlayer)
{
    if (!IsServerPersistenceEnabled() || !GameMode || !NewPlayer) return;

    FU07ServerPlayerSession* Sess = ServerSessions.Find(NewPlayer);
    if (!Sess)
    {
        GameMode->KickU07Player(NewPlayer, TEXT("[ERR_TICKET_INVALID] Thiếu Join Ticket hợp lệ."));
        return;
    }
    Sess->GameMode = GameMode;

    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("jti"), Sess->Ticket.Jti);
    Body->SetStringField(TEXT("character_id"), Sess->Ticket.CharacterId);
    Body->SetStringField(TEXT("account_id"), Sess->Ticket.AccountId);
    Body->SetStringField(TEXT("session_id"), Sess->Ticket.SessionId);
    Body->SetNumberField(TEXT("lease_ttl_seconds"), 30);

    const FString CharIdCopy = Sess->Ticket.CharacterId;
    TWeakObjectPtr<UU07BackendSubsystem> WeakThis(this);
    TWeakObjectPtr<APlayerController> WeakPC(NewPlayer);
    TWeakObjectPtr<AU03EncounterGameMode> WeakGM(GameMode);

    SendHttpJsonRequest(TEXT("POST"), TEXT("/internal/v1/sessions/claim-character"), Body, false, true,
        [WeakThis, WeakPC, WeakGM, CharIdCopy](bool bOk, int32 HttpStatus, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            if (!WeakThis.IsValid()) return;
            UU07BackendSubsystem* Self = WeakThis.Get();

            FU07LeaseInfo Lease;
            FU07CharacterSnapshot Snap;
            bool bValidPayload = false;
            if (bOk && Data.IsValid())
            {
                const TSharedPtr<FJsonObject>* LeaseObj = nullptr;
                const TSharedPtr<FJsonObject>* CharObj = nullptr;
                if (Data->TryGetObjectField(TEXT("lease"), LeaseObj) && LeaseObj
                    && Data->TryGetObjectField(TEXT("character"), CharObj) && CharObj)
                {
                    bValidPayload = AnimeMMORPG::U07::LeaseInfoFromJsonObject(*LeaseObj, Lease)
                        && AnimeMMORPG::U07::CharacterSnapshotFromJsonObject(*CharObj, Snap);
                }
            }

            // Player disconnected while claim was in-flight: immediately release acquired lease!
            if (!WeakPC.IsValid() || !WeakGM.IsValid())
            {
                if (bOk && bValidPayload)
                {
                    FU07ServerPlayerSession Temp;
                    Temp.Lease = Lease;
                    Temp.Snapshot = Snap;
                    Temp.Ticket.CharacterId = Snap.CharacterId;
                    Self->SendServerRelease(Temp, TEXT("disconnect_during_claim"));
                }
                Self->ServerSessions.Remove(WeakPC);
                return;
            }

            APlayerController* PC = WeakPC.Get();
            AU03EncounterGameMode* GM = WeakGM.Get();
            FU07ServerPlayerSession* ActiveSess = Self->ServerSessions.Find(PC);
            if (!ActiveSess)
            {
                if (bOk && bValidPayload)
                {
                    FU07ServerPlayerSession Temp;
                    Temp.Lease = Lease;
                    Temp.Snapshot = Snap;
                    Temp.Ticket.CharacterId = Snap.CharacterId;
                    Self->SendServerRelease(Temp, TEXT("session_removed_during_claim"));
                }
                return;
            }

            if (!bOk || !bValidPayload)
            {
                auto Ev = MakeShared<FJsonObject>();
                Ev->SetStringField(TEXT("event"), TEXT("ClaimRejected"));
                Ev->SetStringField(TEXT("character_id"), CharIdCopy);
                Ev->SetNumberField(TEXT("http_status"), HttpStatus);
                Ev->SetStringField(TEXT("code"), Err.Code.IsEmpty() ? TEXT("ERR_CLAIM_FAILED") : Err.Code);
                Self->EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);

                Self->ServerSessions.Remove(PC);
                GM->KickU07Player(PC, Err.HasError() ? Err.ToDisplayString() : TEXT("[ERR_CLAIM_FAILED] Không thể nạp phiên nhân vật."));
                return;
            }

            ActiveSess->bPendingHydration = false;
            ActiveSess->bHydrated = true;
            ActiveSess->Lease = Lease;
            ActiveSess->Snapshot = Snap;
            ActiveSess->HighestCommittedBuildRevision = Snap.BuildRevision;
            ActiveSess->PendingBuildRevision = Snap.BuildRevision;

            GM->CompleteU07PlayerHydration(PC, Snap);

            if (UWorld* World = GM->GetWorld())
            {
                TWeakObjectPtr<AController> WeakCtrl(PC);
                World->GetTimerManager().SetTimer(
                    ActiveSess->HeartbeatTimer,
                    FTimerDelegate::CreateUObject(Self, &UU07BackendSubsystem::SendServerHeartbeat, WeakCtrl),
                    10.0f,
                    true);
            }

            auto Ev = MakeShared<FJsonObject>();
            Ev->SetStringField(TEXT("event"), TEXT("ClaimSucceeded"));
            Ev->SetStringField(TEXT("character_id"), Snap.CharacterId);
            Ev->SetStringField(TEXT("name"), Snap.Name);
            Ev->SetNumberField(TEXT("profession"), Snap.Profession);
            Ev->SetNumberField(TEXT("spec_tag"), Snap.SpecTag);
            TArray<TSharedPtr<FJsonValue>> Slots;
            for (uint32 Code : Snap.SlotCodes) Slots.Add(MakeShared<FJsonValueNumber>(static_cast<double>(Code)));
            Ev->SetArrayField(TEXT("slot_codes"), Slots);
            Ev->SetNumberField(TEXT("build_revision"), Snap.BuildRevision);
            Ev->SetNumberField(TEXT("lease_epoch"), Lease.LeaseEpoch);
            Ev->SetNumberField(TEXT("level"), Snap.Level);
            Ev->SetNumberField(TEXT("xp"), Snap.XP);
            Ev->SetNumberField(TEXT("gold"), static_cast<double>(Snap.GetGold()));
            Ev->SetObjectField(TEXT("appearance"), AnimeMMORPG::U07::AppearanceToJsonObject(Snap.Appearance));
            Self->EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
        });
}

void UU07BackendSubsystem::SendServerHeartbeat(TWeakObjectPtr<AController> WeakController)
{
    if (!IsServerPersistenceEnabled() || !WeakController.IsValid()) return;
    FU07ServerPlayerSession* Sess = ServerSessions.Find(WeakController.Get());
    if (!Sess || !Sess->bHydrated || Sess->bReleaseSent) return;

    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("character_id"), Sess->Snapshot.CharacterId);
    Body->SetStringField(TEXT("lease_id"), Sess->Lease.LeaseId);
    Body->SetNumberField(TEXT("lease_epoch"), Sess->Lease.LeaseEpoch);
    Body->SetNumberField(TEXT("lease_ttl_seconds"), 30);

    TWeakObjectPtr<UU07BackendSubsystem> WeakThis(this);
    SendHttpJsonRequest(TEXT("POST"), TEXT("/internal/v1/sessions/heartbeat"), Body, false, true,
        [WeakThis, WeakController](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            if (!WeakThis.IsValid()) return;
            UU07BackendSubsystem* Self = WeakThis.Get();
            if (!bOk && (Err.Code == TEXT("ERR_LEASE_FENCED") || Err.Code == TEXT("ERR_LEASE_EXPIRED")))
            {
                Self->KickForFencedLease(WeakController, Err);
                return;
            }
            if (bOk && Data.IsValid() && WeakController.IsValid())
            {
                if (FU07ServerPlayerSession* S = Self->ServerSessions.Find(WeakController.Get()))
                    Data->TryGetStringField(TEXT("expires_at_utc"), S->Lease.ExpiresAtUtc);
            }
        });
}

void UU07BackendSubsystem::KickForFencedLease(TWeakObjectPtr<AController> WeakController, const FU07ApiError& Err)
{
    if (!WeakController.IsValid()) return;
    AController* Ctrl = WeakController.Get();
    FU07ServerPlayerSession* Sess = ServerSessions.Find(Ctrl);
    TWeakObjectPtr<AU03EncounterGameMode> GM = Sess ? Sess->GameMode : nullptr;
    if (Sess)
    {
        if (UWorld* W = Ctrl->GetWorld()) W->GetTimerManager().ClearTimer(Sess->HeartbeatTimer);
        Sess->bReleaseSent = true;
    }
    auto Ev = MakeShared<FJsonObject>();
    Ev->SetStringField(TEXT("event"), TEXT("LeaseFencedKick"));
    Ev->SetStringField(TEXT("code"), Err.Code);
    if (Sess) Ev->SetStringField(TEXT("character_id"), Sess->Snapshot.CharacterId);
    EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);

    ServerSessions.Remove(Ctrl);
    if (GM.IsValid())
    {
        if (auto* PC = Cast<APlayerController>(Ctrl))
            GM->KickU07Player(PC, Err.ToDisplayString());
    }
}

void UU07BackendSubsystem::SendServerRelease(const FU07ServerPlayerSession& Session, const FString& Reason)
{
    if (!IsServerPersistenceEnabled() || Session.Snapshot.CharacterId.IsEmpty() || !Session.Lease.IsValid()) return;

    auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("character_id"), Session.Snapshot.CharacterId);
    Body->SetStringField(TEXT("lease_id"), Session.Lease.LeaseId);
    Body->SetNumberField(TEXT("lease_epoch"), Session.Lease.LeaseEpoch);
    Body->SetStringField(TEXT("reason"), Reason);

    const FString CharId = Session.Snapshot.CharacterId;
    const int32 Epoch = Session.Lease.LeaseEpoch;
    TWeakObjectPtr<UU07BackendSubsystem> WeakThis(this);
    SendHttpJsonRequest(TEXT("POST"), TEXT("/internal/v1/sessions/release-character"), Body, false, true,
        [WeakThis, CharId, Epoch, Reason](bool bOk, int32, const TSharedPtr<FJsonObject>&, const FU07ApiError& Err)
        {
            if (!WeakThis.IsValid()) return;
            auto Ev = MakeShared<FJsonObject>();
            Ev->SetStringField(TEXT("event"), TEXT("LeaseReleased"));
            Ev->SetStringField(TEXT("character_id"), CharId);
            Ev->SetNumberField(TEXT("lease_epoch"), Epoch);
            Ev->SetStringField(TEXT("reason"), Reason);
            Ev->SetBoolField(TEXT("ok"), bOk);
            if (!bOk) Ev->SetStringField(TEXT("code"), Err.Code);
            WeakThis->EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
        });
}

void UU07BackendSubsystem::HandleServerLogout(AController* Exiting)
{
    if (!IsServerPersistenceEnabled() || !Exiting) return;
    FU07ServerPlayerSession* Sess = ServerSessions.Find(Exiting);
    if (!Sess) return;

    if (UWorld* W = Exiting->GetWorld()) W->GetTimerManager().ClearTimer(Sess->HeartbeatTimer);
    if (Sess->bHydrated && !Sess->bReleaseSent)
    {
        Sess->bReleaseSent = true;
        SendServerRelease(*Sess, TEXT("logout"));
    }
    ServerSessions.Remove(Exiting);
}

void UU07BackendSubsystem::HandleServerPawnBuildSwitch(
    APlayerController* PC,
    AnimeMMORPG::U06::EProfession NewProf,
    AnimeMMORPG::U06::ESpecTag NewSpec,
    const TArray<uint32>& SlotCodes)
{
    if (!IsServerPersistenceEnabled() || !PC) return;
    FU07ServerPlayerSession* Sess = ServerSessions.Find(PC);
    if (!Sess || !Sess->bHydrated || Sess->bReleaseSent) return;

    const int32 NextRev = ++Sess->PendingBuildRevision;
    FU07TransactionRequest Req;
    Req.IdempotencyKey = FString::Printf(TEXT("build:%s:rev:%d"), *Sess->Snapshot.CharacterId, NextRev);
    Req.CharacterId = Sess->Snapshot.CharacterId;
    Req.LeaseId = Sess->Lease.LeaseId;
    Req.LeaseEpoch = Sess->Lease.LeaseEpoch;
    Req.TxType = TEXT("build_switch");
    Req.Reason = TEXT("safe_zone_build_switch");
    Req.Operations.Add(FU07TransactionOp::MakeUpdateBuild(
        static_cast<uint8>(NewProf),
        static_cast<uint8>(NewSpec),
        SlotCodes,
        0));

    TWeakObjectPtr<UU07BackendSubsystem> WeakThis(this);
    TWeakObjectPtr<APlayerController> WeakPC(PC);
    CommitServerTransaction(Req,
        [WeakThis, WeakPC, NewProf, NewSpec, SlotCodes](bool bOk, const FU07TransactionReceipt& Receipt, const FU07ApiError& Err)
        {
            if (!WeakThis.IsValid()) return;
            UU07BackendSubsystem* Self = WeakThis.Get();
            if (!bOk)
            {
                auto Ev = MakeShared<FJsonObject>();
                Ev->SetStringField(TEXT("event"), TEXT("BuildPersistFailed"));
                Ev->SetStringField(TEXT("code"), Err.Code);
                Self->EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
                if (Err.Code == TEXT("ERR_LEASE_FENCED") || Err.Code == TEXT("ERR_LEASE_EXPIRED"))
                    Self->KickForFencedLease(WeakPC.Get(), Err);
                return;
            }
            if (WeakPC.IsValid())
            {
                if (FU07ServerPlayerSession* S = Self->ServerSessions.Find(WeakPC.Get()))
                {
                    S->Snapshot.Profession = static_cast<uint8>(NewProf);
                    S->Snapshot.SpecTag = static_cast<uint8>(NewSpec);
                    S->Snapshot.SlotCodes = SlotCodes;
                }
                Self->ApplyReceiptToServerSession(WeakPC.Get(), Receipt, true);
            }
            auto Ev = MakeShared<FJsonObject>();
            Ev->SetStringField(TEXT("event"), TEXT("BuildPersisted"));
            Ev->SetStringField(TEXT("character_id"), Receipt.CharacterId);
            Ev->SetStringField(TEXT("tx_id"), Receipt.TxId);
            Ev->SetStringField(TEXT("idempotency_key"), Receipt.IdempotencyKey);
            Ev->SetNumberField(TEXT("profession"), static_cast<int32>(NewProf));
            Ev->SetNumberField(TEXT("spec_tag"), static_cast<int32>(NewSpec));
            Ev->SetNumberField(TEXT("build_revision"), Receipt.BuildRevision);
            Ev->SetNumberField(TEXT("state_version"), Receipt.StateVersion);
            Self->EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
        });
}

void UU07BackendSubsystem::CommitServerTransaction(
    const FU07TransactionRequest& Request,
    TFunction<void(bool, const FU07TransactionReceipt&, const FU07ApiError&)> Callback)
{
    const TSharedRef<FJsonObject> Body = AnimeMMORPG::U07::TransactionRequestToJsonObject(Request);
    SendHttpJsonRequest(TEXT("POST"), TEXT("/internal/v1/transactions/commit"), Body, false, true,
        [Cb = MoveTemp(Callback)](bool bOk, int32, const TSharedPtr<FJsonObject>& Data, const FU07ApiError& Err)
        {
            FU07TransactionReceipt Receipt;
            const bool bParsed = bOk && Data.IsValid() && AnimeMMORPG::U07::TransactionReceiptFromJsonObject(Data, Receipt);
            if (Cb) Cb(bParsed, Receipt, Err);
        });
}

void UU07BackendSubsystem::CommitServerRewardGrant(
    APlayerController* PC,
    const FString& IdempotencyKey,
    int64 GoldAmount,
    const FString& ItemDefId,
    int32 ItemQty,
    int64 XpAmount,
    const FString& Reason,
    TFunction<void(bool, const FU07TransactionReceipt&, const FU07ApiError&)> Callback,
    const FString& FaultInjectMode)
{
    if (!IsServerPersistenceEnabled() || !PC)
    {
        FU07ApiError Err;
        Err.Code = TEXT("ERR_FORBIDDEN");
        Err.Message = TEXT("Chỉ Dedicated Server đã bật U07 mới có quyền phát thưởng.");
        if (Callback) Callback(false, FU07TransactionReceipt{}, Err);
        return;
    }

    FU07ServerPlayerSession* Sess = ServerSessions.Find(PC);
    if (!Sess || !Sess->bHydrated || Sess->bReleaseSent)
    {
        FU07ApiError Err;
        Err.Code = TEXT("ERR_LEASE_FENCED");
        Err.Message = TEXT("Nhân vật không có phiên hợp lệ trên máy chủ.");
        if (Callback) Callback(false, FU07TransactionReceipt{}, Err);
        return;
    }

    FU07TransactionRequest Req;
    Req.IdempotencyKey = IdempotencyKey;
    Req.CharacterId = Sess->Snapshot.CharacterId;
    Req.LeaseId = Sess->Lease.LeaseId;
    Req.LeaseEpoch = Sess->Lease.LeaseEpoch;
    Req.TxType = TEXT("reward_grant");
    Req.Reason = Reason.IsEmpty() ? TEXT("server_reward_grant") : Reason;
    if (GoldAmount > 0) Req.Operations.Add(FU07TransactionOp::MakeGrantCurrency(TEXT("gold"), GoldAmount));
    if (!ItemDefId.IsEmpty() && ItemQty > 0) Req.Operations.Add(FU07TransactionOp::MakeGrantItem(ItemDefId, ItemQty, true, false));
    if (XpAmount > 0) Req.Operations.Add(FU07TransactionOp::MakeGrantXp(XpAmount));

#if !UE_BUILD_SHIPPING
    if (FaultInjectMode == TEXT("crash_before_commit"))
    {
        auto Ev = MakeShared<FJsonObject>();
        Ev->SetStringField(TEXT("event"), TEXT("FaultInjectedBeforeCommit"));
        Ev->SetStringField(TEXT("character_id"), Req.CharacterId);
        Ev->SetStringField(TEXT("idempotency_key"), Req.IdempotencyKey);
        Ev->SetNumberField(TEXT("lease_epoch"), Req.LeaseEpoch);
        EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
        // Deliberately do NOT send HTTP request; external harness (or immediate abnormal exit) simulates server death before commit.
        return;
    }
#endif

    TWeakObjectPtr<UU07BackendSubsystem> WeakThis(this);
    TWeakObjectPtr<APlayerController> WeakPC(PC);
    CommitServerTransaction(Req,
        [WeakThis, WeakPC, FaultInjectMode, Cb = MoveTemp(Callback)](bool bOk, const FU07TransactionReceipt& Receipt, const FU07ApiError& Err)
        {
            if (!WeakThis.IsValid()) return;
            UU07BackendSubsystem* Self = WeakThis.Get();
#if !UE_BUILD_SHIPPING
            if (bOk && FaultInjectMode == TEXT("crash_after_commit"))
            {
                auto Ev = MakeShared<FJsonObject>();
                Ev->SetStringField(TEXT("event"), TEXT("FaultInjectedAfterCommit"));
                Ev->SetStringField(TEXT("character_id"), Receipt.CharacterId);
                Ev->SetStringField(TEXT("idempotency_key"), Receipt.IdempotencyKey);
                Ev->SetStringField(TEXT("tx_id"), Receipt.TxId);
                Ev->SetBoolField(TEXT("idempotent_replay"), Receipt.bIdempotentReplay);
                Self->EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
                // Deliberately stop BEFORE updating pawn or notifying client so external taskkill simulates crash right after DB COMMIT.
                return;
            }
#endif
            if (bOk && WeakPC.IsValid())
            {
                Self->ApplyReceiptToServerSession(WeakPC.Get(), Receipt, true);
            }
            else if (!bOk && (Err.Code == TEXT("ERR_LEASE_FENCED") || Err.Code == TEXT("ERR_LEASE_EXPIRED")))
            {
                Self->KickForFencedLease(WeakPC.Get(), Err);
            }

            auto Ev = MakeShared<FJsonObject>();
            Ev->SetStringField(TEXT("event"), bOk ? TEXT("RewardCommitted") : TEXT("RewardFailed"));
            if (bOk)
            {
                Ev->SetStringField(TEXT("character_id"), Receipt.CharacterId);
                Ev->SetStringField(TEXT("tx_id"), Receipt.TxId);
                Ev->SetStringField(TEXT("idempotency_key"), Receipt.IdempotencyKey);
                Ev->SetBoolField(TEXT("idempotent_replay"), Receipt.bIdempotentReplay);
                Ev->SetNumberField(TEXT("gold"), static_cast<double>(Receipt.GetGold()));
                Ev->SetNumberField(TEXT("level"), Receipt.Level);
                Ev->SetNumberField(TEXT("xp"), Receipt.XP);
            }
            else
            {
                Ev->SetStringField(TEXT("code"), Err.Code);
            }
            Self->EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
            if (Cb) Cb(bOk, Receipt, Err);
        });
}

// =========================================================================
// Non-Shipping Deterministic E2E File Command Driver (-U07NetTestCommands=)
// =========================================================================

void UU07BackendSubsystem::PollNetTestCommands(UWorld* World)
{
#if !UE_BUILD_SHIPPING
    if (NetTestCommandFile.IsEmpty() || !World) return;
    FString Command;
    if (!FFileHelper::LoadFileToString(Command, *NetTestCommandFile)) return;
    Command.TrimStartAndEndInline();
    if (Command.IsEmpty() || Command == LastNetTestCommand) return;
    LastNetTestCommand = Command;

    TArray<FString> Args;
    Command.ParseIntoArrayWS(Args);
    // Expected format: "<seq> <verb> [args...]"
    if (Args.Num() < 2) return;
    const FString Seq = Args[0];
    const FString Verb = Args[1];

    if (Verb == TEXT("quit"))
    {
        auto Ev = MakeShared<FJsonObject>();
        Ev->SetStringField(TEXT("event"), TEXT("CommandQuit"));
        Ev->SetStringField(TEXT("seq"), Seq);
        EmitStructuredEvent(IsRunningDedicatedServer() ? TEXT("U07_SERVER_EVENT") : TEXT("U07_CLIENT_EVENT"), Ev);
        FPlatformMisc::RequestExit(false);
        return;
    }

    if (IsRunningDedicatedServer() || World->GetNetMode() == NM_DedicatedServer)
    {
        if (Verb == TEXT("dump_sessions"))
        {
            auto Ev = MakeShared<FJsonObject>();
            Ev->SetStringField(TEXT("event"), TEXT("ServerSessionsDump"));
            Ev->SetStringField(TEXT("seq"), Seq);
            TArray<TSharedPtr<FJsonValue>> Arr;
            for (const auto& Pair : ServerSessions)
            {
                auto SObj = MakeShared<FJsonObject>();
                SObj->SetBoolField(TEXT("hydrated"), Pair.Value.bHydrated);
                SObj->SetBoolField(TEXT("pending"), Pair.Value.bPendingHydration);
                SObj->SetStringField(TEXT("character_id"), Pair.Value.Snapshot.CharacterId);
                SObj->SetStringField(TEXT("name"), Pair.Value.Snapshot.Name);
                SObj->SetNumberField(TEXT("profession"), Pair.Value.Snapshot.Profession);
                SObj->SetNumberField(TEXT("spec_tag"), Pair.Value.Snapshot.SpecTag);
                SObj->SetNumberField(TEXT("build_revision"), Pair.Value.Snapshot.BuildRevision);
                SObj->SetNumberField(TEXT("lease_epoch"), Pair.Value.Lease.LeaseEpoch);
                SObj->SetNumberField(TEXT("gold"), static_cast<double>(Pair.Value.Snapshot.GetGold()));
                SObj->SetNumberField(TEXT("level"), Pair.Value.Snapshot.Level);
                SObj->SetNumberField(TEXT("xp"), Pair.Value.Snapshot.XP);
                if (Pair.Key.IsValid())
                {
                    if (auto* Pawn = Cast<AU01Character>(Pair.Key->GetPawn()))
                    {
                        SObj->SetBoolField(TEXT("has_pawn"), true);
                        if (Pawn->Combat)
                        {
                            SObj->SetNumberField(TEXT("pawn_prof"), Pawn->Combat->GetU06Loadout().Profession);
                            SObj->SetNumberField(TEXT("pawn_spec"), Pawn->Combat->GetU06Loadout().Spec);
                            SObj->SetBoolField(TEXT("pawn_safe_zone"), Pawn->Combat->GetU06Loadout().bInSafeZone);
                        }
                    }
                    else SObj->SetBoolField(TEXT("has_pawn"), false);
                }
                Arr.Add(MakeShared<FJsonValueObject>(SObj));
            }
            int32 PlayerPawns = 0;
            for (TActorIterator<AU01Character> It(World); It; ++It)
                if (!It->IsA<AU03Monster>()) ++PlayerPawns;
            Ev->SetNumberField(TEXT("player_pawn_count"), PlayerPawns);
            Ev->SetArrayField(TEXT("sessions"), Arr);
            EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
        }
        else if (Verb == TEXT("grant_reward") && Args.Num() >= 8)
        {
            const FString CharName = Args[2];
            const FString IdemKey = Args[3];
            const int64 Gold = FCString::Atoi64(*Args[4]);
            const FString ItemDef = Args[5];
            const int32 ItemQty = FCString::Atoi(*Args[6]);
            const int64 Xp = FCString::Atoi64(*Args[7]);
            const FString FaultMode = Args.Num() >= 9 ? Args[8] : FString();

            APlayerController* TargetPC = nullptr;
            for (const auto& Pair : ServerSessions)
            {
                if (Pair.Key.IsValid() && Pair.Value.bHydrated && Pair.Value.Snapshot.Name.Equals(CharName, ESearchCase::IgnoreCase))
                {
                    TargetPC = Cast<APlayerController>(Pair.Key.Get());
                    break;
                }
            }
            if (TargetPC)
            {
                CommitServerRewardGrant(TargetPC, IdemKey, Gold, ItemDef, ItemQty, Xp, TEXT("u07_reward_probe"), nullptr, FaultMode);
            }
            else
            {
                auto Ev = MakeShared<FJsonObject>();
                Ev->SetStringField(TEXT("event"), TEXT("RewardTargetNotFound"));
                Ev->SetStringField(TEXT("seq"), Seq);
                Ev->SetStringField(TEXT("name"), CharName);
                EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
            }
        }
        else if (Verb == TEXT("update_quest") && Args.Num() >= 6)
        {
            const FString CharName = Args[2];
            const FString IdemKey = Args[3];
            const FString QuestId = Args[4];
            const FString Status = Args[5];
            const FString Progress = Args.Num() >= 7 ? Args[6] : TEXT("{\"done\":true}");

            FU07ServerPlayerSession* TargetSess = nullptr;
            for (auto& Pair : ServerSessions)
            {
                if (Pair.Key.IsValid() && Pair.Value.bHydrated && Pair.Value.Snapshot.Name.Equals(CharName, ESearchCase::IgnoreCase))
                {
                    TargetSess = &Pair.Value;
                    break;
                }
            }
            if (TargetSess)
            {
                FU07TransactionRequest Req;
                Req.IdempotencyKey = IdemKey;
                Req.CharacterId = TargetSess->Snapshot.CharacterId;
                Req.LeaseId = TargetSess->Lease.LeaseId;
                Req.LeaseEpoch = TargetSess->Lease.LeaseEpoch;
                Req.TxType = TEXT("quest_update");
                Req.Reason = TEXT("u07_quest_probe");
                Req.Operations.Add(FU07TransactionOp::MakeUpdateQuest(QuestId, Status, Progress));
                TWeakObjectPtr<UU07BackendSubsystem> WeakThis(this);
                CommitServerTransaction(Req, [WeakThis, Seq, QuestId, Status](bool bOk, const FU07TransactionReceipt& Receipt, const FU07ApiError& Err)
                {
                    if (!WeakThis.IsValid()) return;
                    auto Ev = MakeShared<FJsonObject>();
                    Ev->SetStringField(TEXT("event"), bOk ? TEXT("QuestCommitted") : TEXT("QuestFailed"));
                    Ev->SetStringField(TEXT("seq"), Seq);
                    Ev->SetStringField(TEXT("quest_def_id"), QuestId);
                    Ev->SetStringField(TEXT("status"), Status);
                    if (bOk)
                    {
                        Ev->SetStringField(TEXT("tx_id"), Receipt.TxId);
                        Ev->SetBoolField(TEXT("idempotent_replay"), Receipt.bIdempotentReplay);
                        Ev->SetNumberField(TEXT("state_version"), Receipt.StateVersion);
                    }
                    else
                    {
                        Ev->SetStringField(TEXT("code"), Err.Code);
                    }
                    WeakThis->EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
                });
            }
        }
        else if (Verb == TEXT("u08_move_player") && Args.Num() >= 6)
        {
            const FString CharName = Args[2];
            const FVector Dest(FCString::Atod(*Args[3]), FCString::Atod(*Args[4]), FCString::Atod(*Args[5]));
            for (const auto& Pair : ServerSessions)
            {
                if (Pair.Key.IsValid() && Pair.Value.bHydrated && Pair.Value.Snapshot.Name.Equals(CharName, ESearchCase::IgnoreCase))
                {
                    if (auto* Pawn = Cast<AU01Character>(Pair.Key->GetPawn()))
                    {
                        Pawn->SetActorLocation(Dest, false, nullptr, ETeleportType::TeleportPhysics);
                        if (auto* W = World->GetSubsystem<UU02CollisionWorld>()) W->RebaseResetSubject(Pawn);
                        auto Ev = MakeShared<FJsonObject>();
                        Ev->SetStringField(TEXT("event"), TEXT("U08PlayerMoved"));
                        Ev->SetStringField(TEXT("seq"), Seq);
                        Ev->SetStringField(TEXT("location"), Pawn->GetActorLocation().ToString());
                        EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
                    }
                    break;
                }
            }
        }
        else if (Verb == TEXT("u08_attack_mob") && Args.Num() >= 5)
        {
            const FString CharName = Args[2];
            const FString MobId = Args[3];
            const int32 RawDmg = FCString::Atoi(*Args[4]);
            AU01Character* Attacker = nullptr;
            for (const auto& Pair : ServerSessions)
            {
                if (Pair.Key.IsValid() && Pair.Value.bHydrated && Pair.Value.Snapshot.Name.Equals(CharName, ESearchCase::IgnoreCase))
                {
                    Attacker = Cast<AU01Character>(Pair.Key->GetPawn());
                    break;
                }
            }
            AU08PvEMonster* Mob = nullptr;
            for (TActorIterator<AU08PvEMonster> It(World); It; ++It)
            {
                if (*It && It->MobSpawnId == MobId) { Mob = *It; break; }
            }
            if (Attacker && Mob && Mob->Vital)
            {
                AnimeMMORPG::U02::FHitCandidate Hit;
                Hit.Id.Target = Mob->Vital->GetLife();
                Hit.RawDamage = RawDmg;
                Hit.TimestampSeconds = World->GetTimeSeconds();
                const auto Res = Mob->Vital->ApplyResolvedModified(Hit, 1.0, 0.99, 1.0, 0.05, 0.0, Attacker);
                auto Ev = MakeShared<FJsonObject>();
                Ev->SetStringField(TEXT("event"), TEXT("U08MobDamaged"));
                Ev->SetStringField(TEXT("seq"), Seq);
                Ev->SetStringField(TEXT("mob_spawn_id"), MobId);
                Ev->SetNumberField(TEXT("hp_after"), Res.AfterHP);
                Ev->SetBoolField(TEXT("died"), Res.bDied);
                EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
            }
        }
        else if (Verb == TEXT("u08_fill_bag") && Args.Num() >= 4)
        {
            const FString CharName = Args[2];
            const int32 TargetBag = FMath::Clamp(FCString::Atoi(*Args[3]), 1, 80);
            for (auto& Pair : ServerSessions)
            {
                if (Pair.Key.IsValid() && Pair.Value.bHydrated && Pair.Value.Snapshot.Name.Equals(CharName, ESearchCase::IgnoreCase))
                {
                    int32 CurrentBag = 0;
                    for (const auto& It : Pair.Value.Snapshot.Items)
                        if (It.Container == TEXT("bag")) ++CurrentBag;
                    const int32 Need = FMath::Max(0, TargetBag - CurrentBag);
                    if (Need > 0)
                    {
                        FU07TransactionRequest Req;
                        Req.IdempotencyKey = FString::Printf(TEXT("u08:e2e:fillbag:%s:v:%d:%d"), *Pair.Value.Snapshot.CharacterId, Pair.Value.Snapshot.StateVersion, Need);
                        Req.CharacterId = Pair.Value.Snapshot.CharacterId;
                        Req.LeaseId = Pair.Value.Lease.LeaseId;
                        Req.LeaseEpoch = Pair.Value.Lease.LeaseEpoch;
                        Req.TxType = TEXT("reward_grant");
                        Req.Reason = TEXT("u08_e2e_bag_fill_probe");
                        for (int32 I = 0; I < Need; ++I)
                            Req.Operations.Add(FU07TransactionOp::MakeGrantItem(TEXT("EQ_HEAD_01"), 1, false, false));
                        TWeakObjectPtr<UU07BackendSubsystem> WeakThis(this);
                        TWeakObjectPtr<APlayerController> WeakPC(Cast<APlayerController>(Pair.Key.Get()));
                        CommitServerTransaction(Req, [WeakThis, WeakPC, Seq](bool bOk, const FU07TransactionReceipt& Rec, const FU07ApiError& Err)
                        {
                            if (bOk && WeakThis.IsValid() && WeakPC.IsValid())
                                WeakThis->ApplyReceiptToServerSession(WeakPC.Get(), Rec, true);
                            if (WeakThis.IsValid())
                            {
                                auto Ev = MakeShared<FJsonObject>();
                                Ev->SetStringField(TEXT("event"), TEXT("U08BagFilled"));
                                Ev->SetStringField(TEXT("seq"), Seq);
                                Ev->SetBoolField(TEXT("ok"), bOk);
                                if (!bOk) Ev->SetStringField(TEXT("code"), Err.Code);
                                WeakThis->EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
                            }
                        });
                    }
                    break;
                }
            }
        }
        else if (Verb == TEXT("u08_kill_player") && Args.Num() >= 3)
        {
            const FString CharName = Args[2];
            for (const auto& Pair : ServerSessions)
            {
                if (Pair.Key.IsValid() && Pair.Value.bHydrated && Pair.Value.Snapshot.Name.Equals(CharName, ESearchCase::IgnoreCase))
                {
                    if (auto* Pawn = Cast<AU01Character>(Pair.Key->GetPawn()); Pawn && Pawn->Vital)
                    {
                        AnimeMMORPG::U02::FHitCandidate Lethal;
                        Lethal.Id.Target = Pawn->Vital->GetLife();
                        Lethal.RawDamage = 99999;
                        Lethal.TimestampSeconds = World->GetTimeSeconds();
                        const auto Res = Pawn->Vital->ApplyResolvedModified(Lethal, 1.0, 0.99, 1.0, 0.05, 0.0, nullptr);
                        auto Ev = MakeShared<FJsonObject>();
                        Ev->SetStringField(TEXT("event"), TEXT("U08PlayerKilled"));
                        Ev->SetStringField(TEXT("seq"), Seq);
                        Ev->SetBoolField(TEXT("died"), Res.bDied);
                        EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
                    }
                    break;
                }
            }
        }
        else if (Verb == TEXT("u09_srv_dungeon_info"))
        {
            auto Ev = MakeShared<FJsonObject>();
            Ev->SetStringField(TEXT("event"), TEXT("U09SrvDungeonInfo"));
            Ev->SetStringField(TEXT("seq"), Seq);
            if (auto* Dungeon = World->GetSubsystem<UU09DungeonWorldSubsystem>())
            {
                Ev->SetStringField(TEXT("instance_id"), Dungeon->GetInstanceId());
                Ev->SetNumberField(TEXT("mode"), static_cast<int32>(Dungeon->GetDungeonMode()));
                Ev->SetNumberField(TEXT("stage"), static_cast<int32>(Dungeon->GetStage()));
                Ev->SetBoolField(TEXT("boss_active"), Dungeon->IsBossEncounterActive());
                Ev->SetNumberField(TEXT("wipe_count"), Dungeon->GetWipeCount());
                Ev->SetNumberField(TEXT("revives_count"), Dungeon->GetRevivesCount());
                Ev->SetStringField(TEXT("anchor"), Dungeon->GetCurrentAnchorId());
                Ev->SetBoolField(TEXT("revive_active"), Dungeon->IsReviveActiveFor(nullptr));
                if (AU09DungeonBoss* Boss = Dungeon->GetActiveBoss(); Boss && Boss->Vital)
                {
                    Ev->SetNumberField(TEXT("boss_hp"), Boss->Vital->GetSnapshot().HP);
                    Ev->SetNumberField(TEXT("boss_max_hp"), Boss->Vital->GetSnapshot().MaxHP);
                    Ev->SetBoolField(TEXT("boss_dead"), Boss->Vital->GetSnapshot().bDead);
                }
            }
            TArray<TSharedPtr<FJsonValue>> PlayersArr;
            for (const auto& Pair : ServerSessions)
            {
                if (!Pair.Key.IsValid() || !Pair.Value.bHydrated) continue;
                auto PObj = MakeShared<FJsonObject>();
                PObj->SetStringField(TEXT("name"), Pair.Value.Snapshot.Name);
                PObj->SetStringField(TEXT("character_id"), Pair.Value.Snapshot.CharacterId);
                PObj->SetNumberField(TEXT("xp"), Pair.Value.Snapshot.XP);
                PObj->SetNumberField(TEXT("level"), Pair.Value.Snapshot.Level);
                PObj->SetNumberField(TEXT("gold"), static_cast<double>(Pair.Value.Snapshot.GetGold()));
                if (auto* Pawn = Cast<AU01Character>(Pair.Key->GetPawn()))
                {
                    if (Pawn->Vital)
                    {
                        PObj->SetNumberField(TEXT("hp"), Pawn->Vital->GetSnapshot().HP);
                        PObj->SetNumberField(TEXT("max_hp"), Pawn->Vital->GetSnapshot().MaxHP);
                        PObj->SetBoolField(TEXT("dead"), Pawn->Vital->GetSnapshot().bDead);
                    }
                    if (Pawn->Progress)
                    {
                        PObj->SetNumberField(TEXT("bag_count"), Pawn->Progress->CountItemsInContainer(TEXT("bag")));
                        PObj->SetNumberField(TEXT("overflow_count"), Pawn->Progress->CountItemsInContainer(TEXT("reward_overflow")));
                    }
                }
                PlayersArr.Add(MakeShared<FJsonValueObject>(PObj));
            }
            Ev->SetArrayField(TEXT("players"), PlayersArr);
            EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
        }
        else if (Verb == TEXT("u09_srv_dungeon_step") && Args.Num() >= 3)
        {
            const FString Action = Args[2];
            auto* Dungeon = World->GetSubsystem<UU09DungeonWorldSubsystem>();
            const double Now = World->GetTimeSeconds();
            bool bHandled = false;
            if (Dungeon)
            {
                if (Action == TEXT("start_run"))
                {
                    bHandled = Dungeon->StartDungeonRunAuthority(Now);
                }
                else if (Action == TEXT("clear_mobs"))
                {
                    AU01Character* CreditPawn = nullptr;
                    for (const auto& Pair : ServerSessions)
                    {
                        if (Pair.Key.IsValid() && Pair.Value.bHydrated)
                        {
                            CreditPawn = Cast<AU01Character>(Pair.Key->GetPawn());
                            if (CreditPawn) break;
                        }
                    }
                    const TArray<TWeakObjectPtr<AU08PvEMonster>> MobsCopy = Dungeon->GetActiveRoomMobs();
                    for (const auto& WMob : MobsCopy)
                    {
                        if (AU08PvEMonster* Mob = WMob.Get(); Mob && Mob->Vital && !Mob->Vital->GetSnapshot().bDead)
                        {
                            AnimeMMORPG::U02::FHitCandidate Hit;
                            Hit.Id.Target = Mob->Vital->GetLife();
                            Hit.RawDamage = 999999;
                            Hit.TimestampSeconds = Now;
                            Mob->Vital->ApplyResolvedModified(Hit, 1.0, 0.99, 1.0, 0.05, 0.0, CreditPawn);
                        }
                    }
                    Dungeon->AfterBarrier(Now);
                    bHandled = true;
                }
                else if (Action == TEXT("enter_boss"))
                {
                    bHandled = Dungeon->EnterBossRoomAuthority(Now);
                }
                else if (Action == TEXT("wipe_all"))
                {
                    for (const auto& Pair : ServerSessions)
                    {
                        if (Pair.Key.IsValid() && Pair.Value.bHydrated)
                        {
                            if (auto* Pawn = Cast<AU01Character>(Pair.Key->GetPawn()); Pawn && Pawn->Vital && !Pawn->Vital->GetSnapshot().bDead)
                            {
                                AnimeMMORPG::U02::FHitCandidate Hit;
                                Hit.Id.Target = Pawn->Vital->GetLife();
                                Hit.RawDamage = 999999;
                                Hit.TimestampSeconds = Now;
                                Pawn->Vital->ApplyResolvedModified(Hit, 1.0, 0.99, 1.0, 0.05, 0.0, Dungeon->GetActiveBoss());
                            }
                        }
                    }
                    Dungeon->AfterBarrier(Now);
                    bHandled = true;
                }
                else if (Action == TEXT("defeat_boss"))
                {
                    AU01Character* CreditPawn = nullptr;
                    for (const auto& Pair : ServerSessions)
                    {
                        if (Pair.Key.IsValid() && Pair.Value.bHydrated)
                        {
                            if (auto* Pawn = Cast<AU01Character>(Pair.Key->GetPawn()); Pawn && Pawn->Vital && !Pawn->Vital->GetSnapshot().bDead)
                            {
                                CreditPawn = Pawn;
                                break;
                            }
                        }
                    }
                    if (AU09DungeonBoss* Boss = Dungeon->GetActiveBoss(); Boss && Boss->Vital && !Boss->Vital->GetSnapshot().bDead)
                    {
                        AnimeMMORPG::U02::FHitCandidate Hit;
                        Hit.Id.Target = Boss->Vital->GetLife();
                        Hit.RawDamage = 999999;
                        Hit.TimestampSeconds = Now;
                        Boss->Vital->ApplyResolvedModified(Hit, 1.0, 0.99, 1.0, 0.05, 0.0, CreditPawn);
                        Dungeon->AfterBarrier(Now);
                        bHandled = true;
                    }
                }
            }
            auto Ev = MakeShared<FJsonObject>();
            Ev->SetStringField(TEXT("event"), TEXT("U09SrvDungeonStep"));
            Ev->SetStringField(TEXT("seq"), Seq);
            Ev->SetStringField(TEXT("action"), Action);
            Ev->SetBoolField(TEXT("ok"), bHandled);
            if (Dungeon) Ev->SetNumberField(TEXT("stage"), static_cast<int32>(Dungeon->GetStage()));
            EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
        }
        else if (Verb == TEXT("u09_srv_pvp_info"))
        {
            auto Ev = MakeShared<FJsonObject>();
            Ev->SetStringField(TEXT("event"), TEXT("U09SrvPvPInfo"));
            Ev->SetStringField(TEXT("seq"), Seq);
            if (auto* PvP = World->GetSubsystem<UU09PvPMatchSubsystem>())
            {
                Ev->SetStringField(TEXT("instance_id"), PvP->GetInstanceId());
                Ev->SetNumberField(TEXT("match_state"), static_cast<int32>(PvP->GetMatchState()));
                Ev->SetNumberField(TEXT("pawn_count"), PvP->GetActivePvPPawnCount());
                TArray<TSharedPtr<FJsonValue>> FightersArr;
                for (int32 I = 0; I < 2; ++I)
                {
                    const auto* Slot = PvP->GetFighterSlot(I);
                    if (!Slot || !Slot->bAssigned) continue;
                    auto FObj = MakeShared<FJsonObject>();
                    FObj->SetNumberField(TEXT("slot"), I);
                    FObj->SetStringField(TEXT("character_id"), Slot->CharacterId);
                    FObj->SetStringField(TEXT("name"), Slot->Name);
                    FObj->SetBoolField(TEXT("disconnected"), Slot->bDisconnected);
                    FObj->SetBoolField(TEXT("restored_pve"), Slot->bRestoredToPvE);
                    if (AU01Character* Pawn = PvP->GetFighterPawn(I))
                    {
                        if (Pawn->Vital)
                        {
                            FObj->SetNumberField(TEXT("hp"), Pawn->Vital->GetSnapshot().HP);
                            FObj->SetNumberField(TEXT("max_hp"), Pawn->Vital->GetSnapshot().MaxHP);
                            FObj->SetBoolField(TEXT("dead"), Pawn->Vital->GetSnapshot().bDead);
                            FObj->SetNumberField(TEXT("attack_factor"), Pawn->Vital->GetAttackFactor());
                            FObj->SetNumberField(TEXT("defense"), Pawn->Vital->GetDefense());
                        }
                        if (Pawn->Combat)
                        {
                            FObj->SetNumberField(TEXT("rule_set"), Pawn->Combat->GetU06Loadout().RuleSet);
                            FObj->SetNumberField(TEXT("spec_tag"), Pawn->Combat->GetU06Loadout().Spec);
                            FObj->SetBoolField(TEXT("in_active_match"), Pawn->Combat->GetU06Loadout().bInActiveMatch);
                        }
                        if (Pawn->Progress)
                        {
                            FObj->SetNumberField(TEXT("eff_max_hp"), Pawn->Progress->GetSummary().EffectiveMaxHP);
                        }
                    }
                    FightersArr.Add(MakeShared<FJsonValueObject>(FObj));
                }
                Ev->SetArrayField(TEXT("fighters"), FightersArr);
            }
            EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
        }
        else if (Verb == TEXT("u09_srv_pvp_step") && Args.Num() >= 3)
        {
            const FString Action = Args[2];
            auto* PvP = World->GetSubsystem<UU09PvPMatchSubsystem>();
            const double Now = World->GetTimeSeconds();
            bool bHandled = false;
            if (PvP)
            {
                if (Action == TEXT("advance_phase"))
                {
                    bHandled = PvP->AdvancePhaseForTestAuthority(Now);
                }
                else if (Action == TEXT("damage") && Args.Num() >= 6)
                {
                    const FString AttName = Args[3];
                    const FString TgtName = Args[4];
                    const int32 RawDmg = FCString::Atoi(*Args[5]);
                    AU01Character* Att = nullptr;
                    AU01Character* Tgt = nullptr;
                    for (int32 I = 0; I < 2; ++I)
                    {
                        if (const auto* S = PvP->GetFighterSlot(I); S && S->bAssigned)
                        {
                            if (S->Name.Equals(AttName, ESearchCase::IgnoreCase) || S->CharacterId == AttName) Att = S->Pawn.Get();
                            if (S->Name.Equals(TgtName, ESearchCase::IgnoreCase) || S->CharacterId == TgtName) Tgt = S->Pawn.Get();
                        }
                    }
                    if (Att && Tgt && Att->Vital && Tgt->Vital && UU09PvPMatchSubsystem::CanDamage(Att, Tgt))
                    {
                        AnimeMMORPG::U02::FHitCandidate Hit;
                        Hit.Id.Action.Source = Att->Vital->GetLife();
                        Hit.Id.Target = Tgt->Vital->GetLife();
                        Hit.RawDamage = RawDmg;
                        Hit.TimestampSeconds = Now;
                        const auto Res = Tgt->Vital->ApplyResolvedModified(Hit, Att->Vital->GetAttackFactor(), 0.99, 1.0, Att->Vital->GetBaseCritChance(), 0.0, Att);
                        PvP->RecordConfirmedHitAuthority(Att, Tgt, Res, false);
                        PvP->AfterBarrier(Now);
                        bHandled = Res.bApplied;
                    }
                }
            }
            auto Ev = MakeShared<FJsonObject>();
            Ev->SetStringField(TEXT("event"), TEXT("U09SrvPvPStep"));
            Ev->SetStringField(TEXT("seq"), Seq);
            Ev->SetStringField(TEXT("action"), Action);
            Ev->SetBoolField(TEXT("ok"), bHandled);
            if (PvP) Ev->SetNumberField(TEXT("match_state"), static_cast<int32>(PvP->GetMatchState()));
            EmitStructuredEvent(TEXT("U07_SERVER_EVENT"), Ev);
        }
        return;
    }

    // Client commands
    APlayerController* LocalPC = World->GetFirstPlayerController();
    if (Verb == TEXT("register") && Args.Num() >= 5)
    {
        RegisterWithInvite(Args[2], Args[3], Args[4], nullptr);
    }
    else if (Verb == TEXT("login") && Args.Num() >= 4)
    {
        Login(Args[2], Args[3], nullptr);
    }
    else if (Verb == TEXT("list_chars"))
    {
        TWeakObjectPtr<UU07BackendSubsystem> WeakThis(this);
        FetchCharacters([WeakThis, Seq](bool bOk, const TArray<FU07CharacterSnapshot>& List, const FU07ApiError& Err)
        {
            if (!WeakThis.IsValid()) return;
            auto Ev = MakeShared<FJsonObject>();
            Ev->SetStringField(TEXT("event"), TEXT("CharactersListed"));
            Ev->SetStringField(TEXT("seq"), Seq);
            Ev->SetBoolField(TEXT("ok"), bOk);
            Ev->SetNumberField(TEXT("count"), List.Num());
            if (!bOk) Ev->SetStringField(TEXT("code"), Err.Code);
            WeakThis->EmitStructuredEvent(TEXT("U07_CLIENT_EVENT"), Ev);
        });
    }
    else if (Verb == TEXT("create_char") && Args.Num() >= 4)
    {
        FU07AppearanceSpec App;
        if (Args.Num() >= 8)
        {
            App.BodyPreset = FCString::Atoi(*Args[4]);
            App.PrimaryTintId = FCString::Atoi(*Args[5]);
            App.AccentTintId = FCString::Atoi(*Args[6]);
            App.HairPreset = FCString::Atoi(*Args[7]);
        }
        const auto Prof = static_cast<AnimeMMORPG::U06::EProfession>(FCString::Atoi(*Args[3]));
        CreateCharacter(Args[2], Prof, App, nullptr);
    }
    else if (Verb == TEXT("join") && Args.Num() >= 3)
    {
        const FString TargetName = Args[2];
        const FString SrvId = Args.Num() >= 4 ? Args[3] : TargetServerId;
        FString FoundCharId;
        for (const auto& C : CachedCharacters)
            if (C.Name.Equals(TargetName, ESearchCase::IgnoreCase) || C.CharacterId == TargetName) { FoundCharId = C.CharacterId; break; }
        if (FoundCharId.IsEmpty())
        {
            auto Ev = MakeShared<FJsonObject>();
            Ev->SetStringField(TEXT("event"), TEXT("JoinCharacterNotFound"));
            Ev->SetStringField(TEXT("seq"), Seq);
            Ev->SetStringField(TEXT("query"), TargetName);
            EmitStructuredEvent(TEXT("U07_CLIENT_EVENT"), Ev);
            return;
        }
        TWeakObjectPtr<UU07BackendSubsystem> WeakThis(this);
        TWeakObjectPtr<APlayerController> WeakPC(LocalPC);
        RequestJoinTicket(FoundCharId, SrvId,
            [WeakThis, WeakPC](bool bOk, const FU07JoinTicketResponse& Resp, const FU07ApiError&)
            {
                if (bOk && WeakThis.IsValid() && WeakPC.IsValid())
                    WeakThis->TravelToServerWithTicket(WeakPC.Get(), Resp.ServerAddress, Resp.Ticket);
            });
    }
    else if (Verb == TEXT("join_raw") && Args.Num() >= 4 && LocalPC)
    {
        TravelToServerWithTicket(LocalPC, Args[2], Args[3]);
    }
    else if (Verb == TEXT("switch_build") && Args.Num() >= 12 && LocalPC)
    {
        if (auto* Pawn = Cast<AU01Character>(LocalPC->GetPawn()); Pawn && Pawn->Combat)
        {
            const auto Prof = static_cast<AnimeMMORPG::U06::EProfession>(FCString::Atoi(*Args[2]));
            const auto Spec = static_cast<AnimeMMORPG::U06::ESpecTag>(FCString::Atoi(*Args[3]));
            TArray<uint32> Slots;
            for (int32 I = 0; I < 8; ++I) Slots.Add(static_cast<uint32>(FCString::Atoi(*Args[4 + I])));
            Pawn->Combat->RequestBuildSwitch(Prof, Spec, Slots);
            auto Ev = MakeShared<FJsonObject>();
            Ev->SetStringField(TEXT("event"), TEXT("ClientBuildSwitchSent"));
            Ev->SetStringField(TEXT("seq"), Seq);
            Ev->SetNumberField(TEXT("profession"), static_cast<int32>(Prof));
            Ev->SetNumberField(TEXT("spec_tag"), static_cast<int32>(Spec));
            EmitStructuredEvent(TEXT("U07_CLIENT_EVENT"), Ev);
        }
    }
    else if (Verb == TEXT("disconnect") && LocalPC)
    {
        auto Ev = MakeShared<FJsonObject>();
        Ev->SetStringField(TEXT("event"), TEXT("ClientDisconnectToBoot"));
        Ev->SetStringField(TEXT("seq"), Seq);
        EmitStructuredEvent(TEXT("U07_CLIENT_EVENT"), Ev);
        UGameplayStatics::OpenLevel(World, TEXT("/Game/AnimeMMORPG/Maps/L_Boot"));
    }
    else if (Verb == TEXT("logout"))
    {
        Logout(nullptr);
    }
    else if (Verb == TEXT("dump_state"))
    {
        auto Ev = MakeShared<FJsonObject>();
        Ev->SetStringField(TEXT("event"), TEXT("ClientStateDump"));
        Ev->SetStringField(TEXT("seq"), Seq);
        Ev->SetStringField(TEXT("world"), World->GetMapName());
        Ev->SetNumberField(TEXT("net_mode"), static_cast<int32>(World->GetNetMode()));
        Ev->SetBoolField(TEXT("has_account_session"), ActiveSession.IsValid());
        if (LocalPC)
        {
            if (const auto* Pawn = Cast<AU01Character>(LocalPC->GetPawn()))
            {
                Ev->SetBoolField(TEXT("has_pawn"), true);
                Ev->SetBoolField(TEXT("has_u07_identity"), Pawn->U07Identity.bHasPersistenceIdentity);
                Ev->SetStringField(TEXT("character_id"), Pawn->U07Identity.CharacterId);
                Ev->SetStringField(TEXT("name"), Pawn->U07Identity.CharacterName);
                Ev->SetNumberField(TEXT("level"), Pawn->U07Identity.Level);
                Ev->SetNumberField(TEXT("xp"), Pawn->U07Identity.XP);
                Ev->SetNumberField(TEXT("gold"), static_cast<double>(Pawn->U07Identity.GoldBalance));
                Ev->SetNumberField(TEXT("build_revision"), Pawn->U07Identity.BuildRevision);
                Ev->SetObjectField(TEXT("appearance"), AnimeMMORPG::U07::AppearanceToJsonObject(Pawn->U07Identity.Appearance));
                if (Pawn->Combat)
                {
                    const auto& L = Pawn->Combat->GetU06Loadout();
                    Ev->SetNumberField(TEXT("profession"), L.Profession);
                    Ev->SetNumberField(TEXT("spec_tag"), L.Spec);
                    Ev->SetBoolField(TEXT("in_safe_zone"), L.bInSafeZone);
                    Ev->SetStringField(TEXT("last_notice"), L.LastNotice);
                    TArray<TSharedPtr<FJsonValue>> Slots;
                    for (uint32 C : L.SlotCodes) Slots.Add(MakeShared<FJsonValueNumber>(static_cast<double>(C)));
                    Ev->SetArrayField(TEXT("slot_codes"), Slots);
                }
            }
            else
            {
                Ev->SetBoolField(TEXT("has_pawn"), false);
            }
        }
        EmitStructuredEvent(TEXT("U07_CLIENT_EVENT"), Ev);
    }
    else if (Verb == TEXT("u08_status") && LocalPC)
    {
        auto Ev = MakeShared<FJsonObject>();
        Ev->SetStringField(TEXT("event"), TEXT("U08ClientStatus"));
        Ev->SetStringField(TEXT("seq"), Seq);
        Ev->SetStringField(TEXT("world"), World->GetMapName());
        if (const auto* Pawn = Cast<AU01Character>(LocalPC->GetPawn()))
        {
            Ev->SetBoolField(TEXT("has_pawn"), true);
            Ev->SetStringField(TEXT("location"), Pawn->GetActorLocation().ToString());
            if (Pawn->Vital)
            {
                Ev->SetNumberField(TEXT("hp"), Pawn->Vital->GetSnapshot().HP);
                Ev->SetNumberField(TEXT("max_hp"), Pawn->Vital->GetSnapshot().MaxHP);
                Ev->SetBoolField(TEXT("dead"), Pawn->Vital->GetSnapshot().bDead);
            }
            if (Pawn->Combat)
            {
                Ev->SetBoolField(TEXT("in_safe_zone"), Pawn->Combat->GetU06Loadout().bInSafeZone);
            }
            if (Pawn->Progress)
            {
                const auto& S = Pawn->Progress->GetSummary();
                Ev->SetBoolField(TEXT("hydrated"), S.bHydrated);
                Ev->SetNumberField(TEXT("level"), S.Level);
                Ev->SetNumberField(TEXT("xp"), S.XP);
                Ev->SetNumberField(TEXT("sp"), S.SkillPointsUnspent);
                Ev->SetNumberField(TEXT("gold"), static_cast<double>(S.GoldBalance));
                Ev->SetNumberField(TEXT("state_version"), S.StateVersion);
                Ev->SetStringField(TEXT("respawn_anchor"), S.RespawnAnchorId);
                Ev->SetNumberField(TEXT("bag_count"), Pawn->Progress->CountItemsInContainer(TEXT("bag")));
                Ev->SetNumberField(TEXT("equipped_count"), Pawn->Progress->CountItemsInContainer(TEXT("equipped")));
                Ev->SetNumberField(TEXT("bank_count"), Pawn->Progress->CountItemsInContainer(TEXT("bank")));
                Ev->SetNumberField(TEXT("overflow_count"), Pawn->Progress->CountItemsInContainer(TEXT("reward_overflow")));
                Ev->SetBoolField(TEXT("awaiting_respawn"), Pawn->Progress->GetRespawnState().bAwaitingRespawn);
                Ev->SetNumberField(TEXT("error_seq"), Pawn->Progress->GetLastErrorBanner().Sequence);
                Ev->SetStringField(TEXT("error_code"), Pawn->Progress->GetLastErrorBanner().ErrorCode);
                Ev->SetStringField(TEXT("error_msg"), Pawn->Progress->GetLastErrorBanner().Message);
                auto RanksObj = MakeShared<FJsonObject>();
                for (const auto& R : Pawn->Progress->GetSkillRanks())
                    RanksObj->SetNumberField(FString::FromInt(R.SkillCode), R.Rank);
                Ev->SetObjectField(TEXT("skill_ranks"), RanksObj);
            }
        }
        else
        {
            Ev->SetBoolField(TEXT("has_pawn"), false);
        }
        EmitStructuredEvent(TEXT("U07_CLIENT_EVENT"), Ev);
    }
    else if (Verb == TEXT("u08_interact") && LocalPC)
    {
        if (auto* Pawn = Cast<AU01Character>(LocalPC->GetPawn()); Pawn && Pawn->Progress)
            Pawn->Progress->RequestInteract();
    }
    else if (Verb == TEXT("u08_respawn") && LocalPC)
    {
        if (auto* Pawn = Cast<AU01Character>(LocalPC->GetPawn()); Pawn && Pawn->Progress)
            Pawn->Progress->RequestRespawn();
    }
    else if (Verb == TEXT("u08_upgrade_skill") && Args.Num() >= 3 && LocalPC)
    {
        if (auto* Pawn = Cast<AU01Character>(LocalPC->GetPawn()); Pawn && Pawn->Progress)
            Pawn->Progress->RequestUpgradeSkill(FCString::Atoi(*Args[2]));
    }
    else if (Verb == TEXT("u08_respec") && LocalPC)
    {
        if (auto* Pawn = Cast<AU01Character>(LocalPC->GetPawn()); Pawn && Pawn->Progress)
            Pawn->Progress->RequestRespecSkills();
    }
    else if (Verb == TEXT("u08_move_bag_to_bank") && LocalPC)
    {
        if (auto* Pawn = Cast<AU01Character>(LocalPC->GetPawn()); Pawn && Pawn->Progress)
        {
            for (const auto& It : Pawn->Progress->GetItems())
            {
                if (It.Container == TEXT("bag"))
                {
                    Pawn->Progress->RequestMoveItem(It.ItemInstanceId, TEXT("bank"), -1);
                    break;
                }
            }
        }
    }
    else if (Verb == TEXT("u08_claim_overflow") && Args.Num() >= 3 && LocalPC)
    {
        if (auto* Pawn = Cast<AU01Character>(LocalPC->GetPawn()); Pawn && Pawn->Progress)
        {
            for (const auto& It : Pawn->Progress->GetItems())
            {
                if (It.Container == TEXT("reward_overflow") && It.ItemDefId == Args[2])
                {
                    Pawn->Progress->RequestClaimOverflowItem(It.ItemInstanceId);
                    break;
                }
            }
        }
    }
    else if (Verb == TEXT("u08_equip") && Args.Num() >= 4 && LocalPC)
    {
        if (auto* Pawn = Cast<AU01Character>(LocalPC->GetPawn()); Pawn && Pawn->Progress)
        {
            const int32 Slot = FCString::Atoi(*Args[3]);
            for (const auto& It : Pawn->Progress->GetItems())
            {
                if (It.Container == TEXT("bag") && It.ItemDefId == Args[2])
                {
                    Pawn->Progress->RequestEquipItem(It.ItemInstanceId, Slot);
                    break;
                }
            }
        }
    }
    else if (Verb == TEXT("u09_status") && LocalPC)
    {
        auto Ev = MakeShared<FJsonObject>();
        Ev->SetStringField(TEXT("event"), TEXT("U09ClientStatus"));
        Ev->SetStringField(TEXT("seq"), Seq);
        Ev->SetStringField(TEXT("world"), World->GetMapName());
        if (const auto* Pawn = Cast<AU01Character>(LocalPC->GetPawn()))
        {
            Ev->SetBoolField(TEXT("has_pawn"), true);
            Ev->SetStringField(TEXT("character_id"), Pawn->U07Identity.CharacterId);
            Ev->SetStringField(TEXT("location"), Pawn->GetActorLocation().ToString());
            if (Pawn->Vital)
            {
                Ev->SetNumberField(TEXT("hp"), Pawn->Vital->GetSnapshot().HP);
                Ev->SetNumberField(TEXT("max_hp"), Pawn->Vital->GetSnapshot().MaxHP);
                Ev->SetBoolField(TEXT("dead"), Pawn->Vital->GetSnapshot().bDead);
                Ev->SetNumberField(TEXT("attack_factor"), Pawn->Vital->GetAttackFactor());
                Ev->SetNumberField(TEXT("defense"), Pawn->Vital->GetDefense());
            }
            if (Pawn->Combat)
            {
                const auto& L = Pawn->Combat->GetU06Loadout();
                Ev->SetNumberField(TEXT("rule_set"), L.RuleSet);
                Ev->SetNumberField(TEXT("profession"), L.Profession);
                Ev->SetNumberField(TEXT("spec_tag"), L.Spec);
                Ev->SetBoolField(TEXT("in_safe_zone"), L.bInSafeZone);
                Ev->SetBoolField(TEXT("in_active_match"), L.bInActiveMatch);
                TArray<TSharedPtr<FJsonValue>> Slots;
                for (uint32 C : L.SlotCodes) Slots.Add(MakeShared<FJsonValueNumber>(static_cast<double>(C)));
                Ev->SetArrayField(TEXT("slot_codes"), Slots);
            }
            if (Pawn->Progress)
            {
                const auto& S = Pawn->Progress->GetSummary();
                Ev->SetNumberField(TEXT("level"), S.Level);
                Ev->SetNumberField(TEXT("xp"), S.XP);
                Ev->SetNumberField(TEXT("gold"), static_cast<double>(S.GoldBalance));
                Ev->SetNumberField(TEXT("eff_max_hp"), S.EffectiveMaxHP);
                Ev->SetNumberField(TEXT("bag_count"), Pawn->Progress->CountItemsInContainer(TEXT("bag")));
                Ev->SetNumberField(TEXT("equipped_count"), Pawn->Progress->CountItemsInContainer(TEXT("equipped")));
                Ev->SetNumberField(TEXT("overflow_count"), Pawn->Progress->CountItemsInContainer(TEXT("reward_overflow")));
                Ev->SetStringField(TEXT("error_code"), Pawn->Progress->GetLastErrorBanner().ErrorCode);
                Ev->SetStringField(TEXT("error_msg"), Pawn->Progress->GetLastErrorBanner().Message);
                Ev->SetNumberField(TEXT("error_seq"), Pawn->Progress->GetLastErrorBanner().Sequence);
            }
        }
        else
        {
            Ev->SetBoolField(TEXT("has_pawn"), false);
        }
        for (TActorIterator<AU09DungeonStateActor> It(World); It; ++It)
        {
            if (*It)
            {
                Ev->SetStringField(TEXT("dungeon_instance_id"), (*It)->InstanceId);
                Ev->SetNumberField(TEXT("dungeon_stage"), static_cast<int32>((*It)->Stage));
                Ev->SetBoolField(TEXT("dungeon_cleared"), (*It)->SharedResult.bCleared);
                break;
            }
        }
        for (TActorIterator<AU09PvPStateActor> It(World); It; ++It)
        {
            if (*It)
            {
                Ev->SetStringField(TEXT("pvp_instance_id"), (*It)->InstanceId);
                Ev->SetNumberField(TEXT("pvp_match_state"), static_cast<int32>((*It)->MatchState));
                break;
            }
        }
        EmitStructuredEvent(TEXT("U07_CLIENT_EVENT"), Ev);
    }
    else if (Verb == TEXT("u09_pvp_prep_build") && Args.Num() >= 11 && LocalPC)
    {
        if (auto* U01PC = Cast<AU01PlayerController>(LocalPC))
        {
            const uint8 Spec = static_cast<uint8>(FCString::Atoi(*Args[2]));
            TArray<uint32> Slots;
            for (int32 I = 0; I < 8; ++I) Slots.Add(static_cast<uint32>(FCString::Atoi(*Args[3 + I])));
            U01PC->ServerRequestPvPPrepBuild(Spec, Slots);
        }
    }
    else if (Verb == TEXT("u09_pvp_forfeit") && LocalPC)
    {
        if (auto* U01PC = Cast<AU01PlayerController>(LocalPC))
        {
            U01PC->ServerRequestPvPForfeit();
        }
    }
    else if (Verb == TEXT("u09_return_hub") && LocalPC)
    {
        if (auto* U01PC = Cast<AU01PlayerController>(LocalPC))
        {
            U01PC->ServerRequestReturnToHub();
        }
    }
#endif
}

// =========================================================================
// UU07WorldBridgeSubsystem
// =========================================================================

void UU07WorldBridgeSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    bTriedAutoOpenOnBoot = false;
    PollAccumulator = 0.f;
#if !UE_BUILD_SHIPPING
    FString CmdFile;
    bHasTestCommandDriver = FParse::Value(FCommandLine::Get(), TEXT("U07NetTestCommands="), CmdFile) && !CmdFile.IsEmpty();
#else
    bHasTestCommandDriver = false;
#endif
}

void UU07WorldBridgeSubsystem::Deinitialize()
{
    CloseAuthOverlay();
    Super::Deinitialize();
}

TStatId UU07WorldBridgeSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UU07WorldBridgeSubsystem, STATGROUP_Tickables);
}

bool UU07WorldBridgeSubsystem::IsTickable() const
{
    const UWorld* W = GetWorld();
    if (!W || (W->WorldType != EWorldType::Game && W->WorldType != EWorldType::PIE)) return false;
    if (bHasTestCommandDriver) return true;
    if (!bTriedAutoOpenOnBoot && W->GetNetMode() != NM_DedicatedServer && W->GetMapName().EndsWith(TEXT("L_Boot")))
    {
        if (const UGameInstance* GI = W->GetGameInstance())
            if (const UU07BackendSubsystem* Sub = GI->GetSubsystem<UU07BackendSubsystem>())
                return Sub->ShouldAutoShowAuthFlowOnBoot();
    }
    return false;
}

void UU07WorldBridgeSubsystem::Tick(float DeltaTime)
{
    UWorld* W = GetWorld();
    if (!W) return;
    UGameInstance* GI = W->GetGameInstance();
    UU07BackendSubsystem* Sub = GI ? GI->GetSubsystem<UU07BackendSubsystem>() : nullptr;
    if (!Sub) return;

    if (!bTriedAutoOpenOnBoot && W->GetNetMode() != NM_DedicatedServer && W->GetMapName().EndsWith(TEXT("L_Boot")) && Sub->ShouldAutoShowAuthFlowOnBoot())
    {
        if (W->GetFirstPlayerController())
        {
            bTriedAutoOpenOnBoot = true;
            OpenAuthOverlayOnLocalPlayer();
        }
    }

    if (bHasTestCommandDriver)
    {
        PollAccumulator += DeltaTime;
        if (PollAccumulator >= 0.1f)
        {
            PollAccumulator = 0.f;
            Sub->PollNetTestCommands(W);
        }
    }
}

void UU07WorldBridgeSubsystem::OpenAuthOverlayOnLocalPlayer()
{
    UWorld* W = GetWorld();
    if (!W || W->GetNetMode() == NM_DedicatedServer) return;
    APlayerController* PC = W->GetFirstPlayerController();
    if (!PC || !PC->IsLocalPlayerController()) return;

    if (!AuthWidget)
        AuthWidget = CreateWidget<UU07AuthFlowWidget>(PC, UU07AuthFlowWidget::StaticClass());
    if (AuthWidget && !AuthWidget->IsInViewport())
    {
        AuthWidget->AddToViewport(50);
        AuthWidget->RefreshFromSubsystem();
        FInputModeUIOnly Mode;
        Mode.SetWidgetToFocus(AuthWidget->TakeWidget());
        Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        PC->SetInputMode(Mode);
        PC->SetShowMouseCursor(true);
    }
}

void UU07WorldBridgeSubsystem::CloseAuthOverlay()
{
    if (AuthWidget)
    {
        if (AuthWidget->IsInViewport()) AuthWidget->RemoveFromParent();
        AuthWidget = nullptr;
    }
}

bool UU07WorldBridgeSubsystem::IsAuthOverlayOpen() const
{
    return AuthWidget && AuthWidget->IsInViewport();
}
