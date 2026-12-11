#include "U06ExtendedBindings.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"

namespace AnimeMMORPG::U06
{
namespace
{
static const TCHAR* ExtendedNames[ExtendedControlCount] = {
    TEXT("SkillR"), TEXT("SkillF"), TEXT("Skill1"), TEXT("Skill2"),
    TEXT("Skill3"), TEXT("Skill4"), TEXT("Reload"), TEXT("SkillScreen")
};
}

FExtendedPreferences::FExtendedPreferences()
    : Keys({EKeys::R, EKeys::F, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::C, EKeys::K})
{
}

bool AllowedExtendedBinding(FKey Key, FString& Reason)
{
    const FKey HardReserved[] = {
        EKeys::Escape, EKeys::LeftAlt, EKeys::RightAlt, EKeys::LeftCommand, EKeys::RightCommand,
        EKeys::I, EKeys::M, EKeys::Tilde, EKeys::AnyKey
    };
    for (FKey Entry : HardReserved)
    {
        if (Key == Entry)
        {
            Reason = TEXT("Phím dành riêng cho menu/hệ thống.");
            return false;
        }
    }
    if (!Key.IsValid() || Key.IsGamepadKey() || Key.IsTouch() || Key.IsAnalog()
        || Key == EKeys::MouseScrollUp || Key == EKeys::MouseScrollDown)
    {
        Reason = TEXT("Chỉ nhận một phím bàn phím hoặc nút chuột, không nhận trục/cuộn/tay cầm.");
        return false;
    }
    if (Key.IsMouseButton() && Key != EKeys::LeftMouseButton && Key != EKeys::RightMouseButton
        && Key != EKeys::MiddleMouseButton && Key != EKeys::ThumbMouseButton && Key != EKeys::ThumbMouseButton2)
    {
        Reason = TEXT("Nút chuột này được dành riêng.");
        return false;
    }
    Reason.Empty();
    return true;
}

FString ExtendedBindingError(const U01::FPreferences& Base, const FExtendedPreferences& Ext, int32 Action, FKey Key, bool bChord)
{
    if (Action < 0 || Action >= ExtendedControlCount) return TEXT("Hành động mở rộng không hợp lệ.");
    if (bChord) return TEXT("Chỉ nhận một phím/nút, không nhận tổ hợp.");
    FString Reason;
    if (!AllowedExtendedBinding(Key, Reason)) return Reason;
    const FKey Canon = U01::CanonicalKey(Key);
    for (int32 I = 0; I < Base.Keys.Num(); ++I)
    {
        if (U01::CanonicalKey(Base.Keys[I]) == Canon)
            return TEXT("Phím đã trùng với hành động điều khiển cơ bản; không tự đổi chỗ.");
    }
    for (int32 I = 0; I < Ext.Keys.Num(); ++I)
    {
        if (I != Action && U01::CanonicalKey(Ext.Keys[I]) == Canon)
            return FString::Printf(TEXT("Phím đã dùng cho %s; không tự đổi chỗ."), ExtendedNames[I]);
    }
    return FString();
}

FString EncodePreferencesV3(const U01::FPreferences& Base, const FExtendedPreferences& Ext)
{
    TSharedPtr<FJsonObject> Json;
    FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(U01::EncodePreferences(Base)), Json);
    if (!Json.IsValid()) Json = MakeShared<FJsonObject>();
    Json->SetNumberField(TEXT("version"), 3);
    auto ExtObj = MakeShared<FJsonObject>();
    for (int32 I = 0; I < ExtendedControlCount; ++I)
    {
        const FKey K = Ext.Keys.IsValidIndex(I) ? Ext.Keys[I] : FExtendedPreferences().Keys[I];
        ExtObj->SetStringField(ExtendedNames[I], K.ToString());
    }
    Json->SetObjectField(TEXT("u06Bindings"), ExtObj);
    FString Text;
    FJsonSerializer::Serialize(Json.ToSharedRef(), TJsonWriterFactory<>::Create(&Text));
    return Text;
}

FString DecodePreferencesV3(const FString& Text, U01::FPreferences& OutBase, FExtendedPreferences& OutExt)
{
    OutBase = U01::FPreferences();
    OutExt = FExtendedPreferences();
    TSharedPtr<FJsonObject> Json;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Json) || !Json.IsValid())
        return TEXT("File thiết lập lỗi JSON: dùng mặc định, chưa ghi đè file.");
    double Version = 0.;
    if (!Json->HasTypedField<EJson::Number>(TEXT("version")) || !Json->TryGetNumberField(TEXT("version"), Version)
        || (Version != 1. && Version != 2. && Version != 3.))
        return TEXT("Version thiết lập chưa hỗ trợ: dùng mặc định, chưa ghi đè file.");

    // Decode base fields via v2 decoder (temporarily passing version=2 if version==3 so U01 decoder validates base fields).
    FString BasePayload = Text;
    if (Version == 3.)
    {
        Json->SetNumberField(TEXT("version"), 2);
        BasePayload.Empty();
        FJsonSerializer::Serialize(Json.ToSharedRef(), TJsonWriterFactory<>::Create(&BasePayload));
        Json->SetNumberField(TEXT("version"), 3);
    }
    FString BaseNotice = U01::DecodePreferences(BasePayload, OutBase);

    TArray<FString> Restored;
    FExtendedPreferences Defaults;
    if (Version == 3.)
    {
        const TSharedPtr<FJsonObject>* ExtObj = nullptr;
        Json->TryGetObjectField(TEXT("u06Bindings"), ExtObj);
        bool Recover[ExtendedControlCount] = {};
        for (int32 I = 0; I < ExtendedControlCount; ++I)
        {
            FString Name, Why;
            if (!ExtObj || !ExtObj->IsValid() || !(*ExtObj)->HasTypedField<EJson::String>(ExtendedNames[I])
                || !(*ExtObj)->TryGetStringField(ExtendedNames[I], Name) || !AllowedExtendedBinding(FKey(*Name), Why))
                Recover[I] = true;
            else
                OutExt.Keys[I] = U01::CanonicalKey(FKey(*Name));
        }
        // Check cross-conflict against OutBase and intra-conflict within OutExt.
        for (int32 I = 0; I < ExtendedControlCount; ++I)
        {
            if (Recover[I]) continue;
            for (const FKey& BaseKey : OutBase.Keys)
                if (U01::CanonicalKey(BaseKey) == OutExt.Keys[I]) { Recover[I] = true; break; }
        }
        for (int32 I = 0; I < ExtendedControlCount; ++I)
            for (int32 J = I + 1; J < ExtendedControlCount; ++J)
                if (!Recover[I] && !Recover[J] && OutExt.Keys[I] == OutExt.Keys[J]) { Recover[I] = Recover[J] = true; }
        bool Changed = false;
        do
        {
            Changed = false;
            for (int32 I = 0; I < ExtendedControlCount; ++I)
                if (Recover[I])
                    for (int32 J = 0; J < ExtendedControlCount; ++J)
                        if (!Recover[J] && Defaults.Keys[I] == OutExt.Keys[J]) { Recover[J] = true; Changed = true; }
        } while (Changed);
        for (int32 I = 0; I < ExtendedControlCount; ++I)
            if (Recover[I]) { OutExt.Keys[I] = Defaults.Keys[I]; Restored.Add(ExtendedNames[I]); }
    }
    else
    {
        // v1/v2 migration: keep defaults for U06 keys unless a valid legacy key occupies the default (e.g., Reload 'C').
        for (int32 I = 0; I < ExtendedControlCount; ++I)
        {
            for (int32 B = 0; B < OutBase.Keys.Num(); ++B)
            {
                if (U01::CanonicalKey(OutBase.Keys[B]) == OutExt.Keys[I])
                {
                    OutBase.Keys[B] = U01::FPreferences().Keys[B];
                    Restored.Add(FString::Printf(TEXT("Base[%d] conflict with %s"), B, ExtendedNames[I]));
                }
            }
        }
    }

    if (BaseNotice.IsEmpty() && Restored.IsEmpty()) return FString();
    if (BaseNotice.IsEmpty()) return TEXT("Đã khôi phục U06: ") + FString::Join(Restored, TEXT(", ")) + TEXT(".");
    if (Restored.IsEmpty()) return BaseNotice;
    return BaseNotice + TEXT(" | U06: ") + FString::Join(Restored, TEXT(", "));
}
}
