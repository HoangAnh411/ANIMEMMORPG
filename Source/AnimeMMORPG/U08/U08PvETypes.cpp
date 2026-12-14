#include "U08PvETypes.h"
#include "U09/U09Types.h"

namespace AnimeMMORPG::U08
{
FU08PvECatalog::FU08PvECatalog()
{
    // ------------------------------------------------------------------
    // 16 Item Definitions (100% synced with Docs/U08/catalog_manifest_v2.json)
    // Zero move-speed or animation-speed modifiers (Description.md §3).
    // ------------------------------------------------------------------
    Items = {
        // 5 preserved U07 definitions
        { TEXT("WPN_KV_TRAIN_01"), TEXT("Kiếm Tập Luyện"), TEXT("equipment"), TEXT("common"), 0, 1, true, false, 0x01, 0, 0.0, 0.0, 0.0 },
        { TEXT("WPN_CX_TRAIN_01"), TEXT("Súng Tập Luyện"), TEXT("equipment"), TEXT("common"), 0, 1, true, false, 0x02, 0, 0.0, 0.0, 0.0 },
        { TEXT("MAT_SCRAP_IRON_01"), TEXT("Vụn Sắt Cơ Khí"), TEXT("material"), TEXT("common"), -1, 999, false, true, 0x03, 0, 0.0, 0.0, 0.0 },
        { TEXT("EQ_CHARM_TEST_01"), TEXT("Bùa Thử Nghiệm"), TEXT("equipment"), TEXT("uncommon"), 6, 1, true, true, 0x03, 40, 0.0, 0.0, 0.03 },
        { TEXT("QITEM_TOKEN_01"), TEXT("Mảnh Chứng Nhận"), TEXT("quest_item"), TEXT("common"), -1, 99, false, false, 0x03, 0, 0.0, 0.0, 0.0 },
        // 11 new U08 PvE definitions
        { TEXT("WPN_KV_IRON_02"), TEXT("Kiếm Thép Tiền Đồn"), TEXT("equipment"), TEXT("uncommon"), 0, 1, true, true, 0x01, 40, 0.10, 0.0, 0.0 },
        { TEXT("WPN_CX_IRON_02"), TEXT("Súng Cơ Khí Tiền Đồn"), TEXT("equipment"), TEXT("uncommon"), 0, 1, true, true, 0x02, 40, 0.10, 0.0, 0.0 },
        { TEXT("EQ_HEAD_01"), TEXT("Mũ Giáp Trinh Sát"), TEXT("equipment"), TEXT("common"), 1, 1, true, true, 0x03, 60, 0.0, 5.0, 0.0 },
        { TEXT("EQ_BODY_01"), TEXT("Giáp Thân Cơ Khí"), TEXT("equipment"), TEXT("uncommon"), 2, 1, true, true, 0x03, 100, 0.0, 10.0, 0.0 },
        { TEXT("EQ_HANDS_01"), TEXT("Găng Tay Hộ Vệ"), TEXT("equipment"), TEXT("common"), 3, 1, true, true, 0x03, 0, 0.04, 3.0, 0.0 },
        { TEXT("EQ_BOOTS_01"), TEXT("Giày Thép Dã Chiến"), TEXT("equipment"), TEXT("common"), 5, 1, true, true, 0x03, 50, 0.0, 4.0, 0.0 },
        { TEXT("EQ_CHARM_01"), TEXT("Bùa Cơ Năng"), TEXT("equipment"), TEXT("uncommon"), 6, 1, true, true, 0x03, 50, 0.0, 0.0, 0.05 },
        { TEXT("EQ_ELITE_RING_01"), TEXT("Nhẫn Chỉ Huy Cơ Giới"), TEXT("equipment"), TEXT("rare"), 6, 1, true, true, 0x03, 120, 0.08, 0.0, 0.05 },
        { TEXT("MAT_MECH_CORE_01"), TEXT("Lõi Cơ Giới"), TEXT("material"), TEXT("uncommon"), -1, 999, false, true, 0x03, 0, 0.0, 0.0, 0.0 },
        { TEXT("MAT_ELITE_CORE_01"), TEXT("Lõi Tinh Anh Cơ Giới"), TEXT("material"), TEXT("rare"), -1, 999, false, true, 0x03, 0, 0.0, 0.0, 0.0 },
        { TEXT("QITEM_MELEE_CORE_01"), TEXT("Mảnh Lõi Vệ Binh"), TEXT("quest_item"), TEXT("common"), -1, 99, false, false, 0x03, 0, 0.0, 0.0, 0.0 },
    };

    // ------------------------------------------------------------------
    // 6 U08 Quests (Docs/U08/PVE_CONTENT_SPEC.md §3)
    // ------------------------------------------------------------------
    Quests = {
        {
            TEXT("Q_U08_01"),
            TEXT("Nhập Môn Tiền Đồn"),
            TEXT("Chạy nước rút (Ctrl), nhảy qua bậc tập (Space) và kích hoạt Checkpoint Hub bằng [G]."),
            TEXT(""),
            {
                { TEXT("sprint_gate"), TEXT("Chạy nước rút qua cổng tập"), 1 },
                { TEXT("jump_step"), TEXT("Nhảy qua bậc sân tập"), 1 },
                { TEXT("activate_hub_checkpoint"), TEXT("Kích hoạt Checkpoint Cổng Trung Tâm [G]"), 1 },
            },
            100, 50, {}, TEXT(""), TEXT("")
        },
        {
            TEXT("Q_U08_02"),
            TEXT("Rèn Lưỡi & Nhắm Bắn"),
            TEXT("Hạ 3 Vệ Binh Cơ Khí tại Bãi 1 và nhặt 2 Mảnh Lõi Vệ Binh bằng [G]."),
            TEXT("Q_U08_01"),
            {
                { TEXT("kill_melee"), TEXT("Hạ Vệ Binh Cơ Khí (Cận chiến)"), 3 },
                { TEXT("collect_melee_core"), TEXT("Nhặt Mảnh Lõi Vệ Binh [G]"), 2 },
            },
            250, 80, { { TEXT("MAT_SCRAP_IRON_01"), 5 } }, TEXT(""), TEXT("")
        },
        {
            TEXT("Q_U08_03"),
            TEXT("Đọc Đòn & Phòng Thủ"),
            TEXT("Phòng thủ thành công 2 đòn (Đỡ/Parry với Kiếm Vũ hoặc Né Shift rời vùng đánh) và hạ 2 Vệ Binh."),
            TEXT("Q_U08_02"),
            {
                { TEXT("defend_attack"), TEXT("Đỡ/Parry hoặc Né thành công đòn địch"), 2 },
                { TEXT("kill_melee"), TEXT("Hạ Vệ Binh Cơ Khí"), 2 },
            },
            450, 100, { { TEXT("EQ_BODY_01"), 1 } }, TEXT(""), TEXT("")
        },
        {
            TEXT("Q_U08_04"),
            TEXT("Kỹ Năng, Nâng Bậc & Biến Thức"),
            TEXT("Trong Khu An Toàn, mở [K] nâng bậc 1 kỹ năng & chỉnh build; sau đó hạ 2 Xạ Thủ và 2 Săn Mồi."),
            TEXT("Q_U08_03"),
            {
                { TEXT("upgrade_any_skill"), TEXT("Nâng bậc 1 kỹ năng tại [K]"), 1 },
                { TEXT("apply_build_change"), TEXT("Áp dụng đổi Biến Thức / ô kỹ năng"), 1 },
                { TEXT("kill_ranged"), TEXT("Hạ Xạ Thủ Cơ Khí (Tầm xa)"), 2 },
                { TEXT("kill_mobile"), TEXT("Hạ Săn Mồi Cơ Giới (Cơ động)"), 2 },
            },
            700, 150, {}, TEXT("WPN_KV_IRON_02"), TEXT("WPN_CX_IRON_02")
        },
        {
            TEXT("Q_U08_05"),
            TEXT("Hành Trang & Điểm Hồi Sinh"),
            TEXT("Mở [I] mặc 1 trang bị mới (ngoài chiến đấu) và kích hoạt Checkpoint Tiền Đồn Hoang Dã [G]."),
            TEXT("Q_U08_04"),
            {
                { TEXT("equip_new_gear"), TEXT("Trang bị 1 món đồ mới qua [I]"), 1 },
                { TEXT("activate_outpost_checkpoint"), TEXT("Kích hoạt Checkpoint Trạm Tiền Đồn [G]"), 1 },
            },
            1000, 200, { { TEXT("EQ_CHARM_01"), 1 }, { TEXT("MAT_MECH_CORE_01"), 3 } }, TEXT(""), TEXT("")
        },
        {
            TEXT("Q_U08_06"),
            TEXT("Thử Thách Chỉ Huy Cơ Giới"),
            TEXT("Hạ Chỉ Huy Cơ Giới tại Sân Tinh Anh (đơn hoặc tổ đội <= 4 người cùng chia sẻ mục tiêu trong 30 m)."),
            TEXT("Q_U08_05"),
            {
                { TEXT("kill_elite"), TEXT("Hạ Chỉ Huy Cơ Giới (Tinh Anh)"), 1 },
            },
            1400, 350, { { TEXT("EQ_ELITE_RING_01"), 1 }, { TEXT("MAT_ELITE_CORE_01"), 3 } }, TEXT(""), TEXT("")
        },
    };

    // ------------------------------------------------------------------
    // 4 Monster Archetypes (Docs/U08/PVE_CONTENT_SPEC.md §2)
    // ------------------------------------------------------------------
    Monsters = {
        { TEXT("U08_MELEE"), TEXT("Vệ Binh Cơ Khí"), false, 600, 300.0, 1000.0, 1500.0, 20.0, 60, 12, TEXT("MAT_SCRAP_IRON_01"), 1, TEXT(""), { 7001u }, false },
        { TEXT("U08_RANGED"), TEXT("Xạ Thủ Cơ Khí"), false, 450, 280.0, 1400.0, 1800.0, 22.0, 75, 15, TEXT("MAT_SCRAP_IRON_01"), 2, TEXT("EQ_HEAD_01"), { 7002u }, false },
        { TEXT("U08_MOBILE"), TEXT("Săn Mồi Cơ Giới"), false, 520, 450.0, 1200.0, 1600.0, 22.0, 85, 18, TEXT("MAT_MECH_CORE_01"), 1, TEXT("EQ_HANDS_01"), { 7003u, 7004u }, false },
        { TEXT("U08_ELITE"), TEXT("Chỉ Huy Cơ Giới [Tinh Anh]"), true, 2200, 350.0, 1400.0, 2000.0, 35.0, 300, 60, TEXT("MAT_ELITE_CORE_01"), 1, TEXT("EQ_ELITE_RING_01"), { 7005u, 7006u, 7007u }, true },
    };

    // ------------------------------------------------------------------
    // 4 Respawn Anchors (2 U07 preserved + 2 U08 PvE)
    // ------------------------------------------------------------------
    Anchors = {
        { TEXT("SAFE_HUB_DEFAULT"), TEXT("/Game/AnimeMMORPG/Maps/L_NetworkLab"), TEXT("Khu An Toàn NetworkLab"), FVector(14000.0, -1200.0, 98.15), 0.f },
        { TEXT("COMBAT_LAB_SAFE"), TEXT("/Game/AnimeMMORPG/Maps/L_CharacterCombatLab"), TEXT("Khu An Toàn CombatLab"), FVector(0.0, 0.0, 98.15), 0.f },
        { TEXT("U08_HUB_GATE"), TEXT("/Game/AnimeMMORPG/Maps/L_U08_PvESlice"), TEXT("Cổng Trung Tâm Tiền Đồn"), FVector(-1800.0, 0.0, 98.15), 0.f },
        { TEXT("U08_FIELD_OUTPOST"), TEXT("/Game/AnimeMMORPG/Maps/L_U08_PvESlice"), TEXT("Trạm Tiền Đồn Hoang Dã"), FVector(4500.0, 0.0, 98.15), 0.f },
    };
}

const FU08PvECatalog& FU08PvECatalog::Get()
{
    static const FU08PvECatalog Instance;
    return Instance;
}

const FU08ItemDefinition* FU08PvECatalog::FindItem(const FString& ItemDefId) const
{
    if (const FU08ItemDefinition* Found = Items.FindByPredicate([&](const FU08ItemDefinition& D) { return D.ItemDefId == ItemDefId; }))
    {
        return Found;
    }
    return AnimeMMORPG::U09::FindU09ItemDefinition(ItemDefId);
}

const FU08QuestDefinition* FU08PvECatalog::FindQuest(const FString& QuestDefId) const
{
    return Quests.FindByPredicate([&](const FU08QuestDefinition& D) { return D.QuestDefId == QuestDefId; });
}

const FU08MonsterArchetypeDef* FU08PvECatalog::FindMonster(const FString& ArchetypeId) const
{
    return Monsters.FindByPredicate([&](const FU08MonsterArchetypeDef& D) { return D.ArchetypeId == ArchetypeId; });
}

const FU08RespawnAnchorDef* FU08PvECatalog::FindAnchor(const FString& AnchorId) const
{
    return Anchors.FindByPredicate([&](const FU08RespawnAnchorDef& D) { return D.AnchorId == AnchorId; });
}

int32 FU08PvECatalog::XpToNextLevel(int32 Level)
{
    static constexpr int32 Table[9] = { 100, 250, 450, 700, 1000, 1400, 1900, 2500, 3200 };
    if (Level < 1 || Level >= ClosedTestLevelCap) return 0;
    return Table[Level - 1];
}

int32 FU08PvECatalog::TotalSkillPointsForLevel(int32 Level)
{
    const int32 Clamped = FMath::Clamp(Level, 1, ClosedTestLevelCap);
    return FMath::Max(0, Clamped - 1);
}

double FU08PvECatalog::SkillRankPvEMultiplier(int32 SkillRank, U06::ERuleSet RuleSet)
{
    if (RuleSet == U06::ERuleSet::PvP) return 1.0;
    const int32 Clamped = FMath::Clamp(SkillRank, 1, MaxSkillRank);
    return 1.0 + 0.12 * double(Clamped - 1);
}

FU08EffectiveStats FU08PvECatalog::ComputeEffectiveStats(
    int32 Level,
    U06::EProfession Profession,
    const TArray<FU07ItemInstance>& Items,
    U06::ERuleSet RuleSet)
{
    FU08EffectiveStats Out;
    // Hard architectural invariant (Description.md §13, U06.07, U09.07):
    // PvP ALWAYS runs normalized baseline stats with 0% leak from PvE level or gear.
    if (RuleSet == U06::ERuleSet::PvP)
    {
        return Out;
    }

    const int32 ClampedLvl = FMath::Clamp(Level, 1, ClosedTestLevelCap);
    const int32 LvlAbove1 = ClampedLvl - 1;
    Out.MaxHP = 1000 + LvlAbove1 * 50;
    Out.AttackFactor = 1.0 + double(LvlAbove1) * 0.04;
    Out.Defense = double(LvlAbove1) * 2.0;
    Out.BaseCritChance = BaseCritChanceDefault;

    const FU08PvECatalog& Cat = Get();
    for (const FU07ItemInstance& Inst : Items)
    {
        if (Inst.Container != TEXT("equipped")) continue;
        const FU08ItemDefinition* Def = Cat.FindItem(Inst.ItemDefId);
        if (!Def || Def->Category != TEXT("equipment")) continue;
        if (!Def->AllowsProfession(Profession))
        {
            ++Out.EquippedIncompatibleCount;
            continue; // Description.md §3: gear incompatible with current profession is disabled.
        }
        ++Out.EquippedValidCount;
        Out.MaxHP += Def->BonusMaxHP;
        Out.AttackFactor += Def->BonusAttackFactor;
        Out.Defense += Def->BonusDefense;
        Out.BaseCritChance += Def->BonusCritChance;
    }

    Out.BaseCritChance = FMath::Clamp(Out.BaseCritChance, BaseCritChanceDefault, MaxCritChanceCap);
    return Out;
}

FU08QuestShareDecision FU08PvECatalog::EvaluateQuestShareEligibility(const FU08QuestShareCandidate& C)
{
    if (!C.bHasActiveQuest) return { false, TEXT("ERR_NO_ACTIVE_QUEST") };
    if (!C.bSameInstance) return { false, TEXT("ERR_DIFFERENT_INSTANCE") };
    if (!C.bAlive) return { false, TEXT("ERR_CANDIDATE_DEAD") };
    if (C.bInSafeHub) return { false, TEXT("ERR_IN_SAFE_HUB") };
    if (!FMath::IsFinite(C.DistanceCm) || C.DistanceCm > QuestShareRadiusCm)
        return { false, TEXT("INFO_QUEST_SHARE_OUT_OF_RANGE") };
    if (C.bSameSquad || C.bDealtValidDamage)
        return { true, FString() };
    return { false, TEXT("ERR_NO_CONTRIBUTION") };
}

FString FormatUserErrorMessage(
    const FString& ErrorCode,
    const FString& RawDetail,
    const TArray<FString>& SecretsToRedact)
{
    auto Sanitize = [&SecretsToRedact](FString Text) -> FString
    {
        Text = U07::RedactSecretsForLog(Text, SecretsToRedact);
        // Defensively scrub bearer tokens, scrypt hashes, or raw server keys if ever echoed.
        const int32 BearerIdx = Text.Find(TEXT("Bearer "), ESearchCase::IgnoreCase);
        if (BearerIdx != INDEX_NONE) Text = Text.Left(BearerIdx) + TEXT("Bearer [REDACTED]");
        const int32 ScryptIdx = Text.Find(TEXT("scrypt$"), ESearchCase::IgnoreCase);
        if (ScryptIdx != INDEX_NONE) Text = Text.Left(ScryptIdx) + TEXT("[REDACTED]");
        return Text;
    };

    FString Base;
    if (ErrorCode == TEXT("ERR_INVENTORY_FULL"))
        Base = TEXT("[KHO DAY] Kho nhân vật (80/80 ô) đã đầy. Hãy dọn túi hoặc cất đồ vào Rương Kho trước khi nhận.");
    else if (ErrorCode == TEXT("INFO_REWARD_OVERFLOW"))
        Base = TEXT("[KHO THUONG] Túi đồ đầy — vật phẩm thưởng đã chuyển an toàn vào Kho Nhận Thưởng ([I]).");
    else if (ErrorCode == TEXT("ERR_INSUFFICIENT_SKILL_POINTS"))
        Base = TEXT("[THIEU DIEU KIEN] Không đủ điểm kỹ năng chưa sử dụng (cần ít nhất 1 SP).");
    else if (ErrorCode == TEXT("ERR_SKILL_MAX_RANK"))
        Base = TEXT("[THIEU DIEU KIEN] Kỹ năng đã đạt bậc tối đa (3/3).");
    else if (ErrorCode == TEXT("ERR_NOT_IN_SAFE_ZONE") || ErrorCode == TEXT("ERR_SAFE_ZONE_REQUIRED"))
        Base = TEXT("[THIEU DIEU KIEN] Cần đứng trong Khu An Toàn để thực hiện thao tác này.");
    else if (ErrorCode == TEXT("ERR_IN_COMBAT"))
        Base = TEXT("[THIEU DIEU KIEN] Không thể thực hiện khi đang trong chiến đấu (chờ đủ 10 giây ngoài giao tranh).");
    else if (ErrorCode == TEXT("ERR_WRONG_PROFESSION"))
        Base = TEXT("[THIEU DIEU KIEN] Trang bị không tương thích với nghề hiện tại.");
    else if (ErrorCode == TEXT("ERR_QUEST_PREREQ"))
        Base = TEXT("[THIEU DIEU KIEN] Bạn cần hoàn thành và trả nhiệm vụ trước đó trong chuỗi.");
    else if (ErrorCode == TEXT("ERR_OUT_OF_RANGE"))
        Base = TEXT("[THIEU DIEU KIEN] Đứng quá xa mục tiêu để tương tác.");
    else if (ErrorCode == TEXT("INFO_QUEST_SHARE_OUT_OF_RANGE"))
        Base = TEXT("[NGOAI TAM 30m] Mục tiêu bị hạ ngoài phạm vi 30 m nên không được chia sẻ tiến độ.");
    else if (ErrorCode == TEXT("ERR_NETWORK") || ErrorCode == TEXT("ERR_SERVER_DISCONNECTED"))
        Base = TEXT("[MAT KET NOI] Mất kết nối tới máy chủ / Backend tạm gián đoạn. Tiến trình đã lưu an toàn — bấm Thử lại hoặc Về màn hình Đăng nhập.");
    else if (ErrorCode == TEXT("ERR_LEASE_FENCED") || ErrorCode == TEXT("ERR_LEASE_EXPIRED") || ErrorCode == TEXT("ERR_SESSION_EXPIRED") || ErrorCode == TEXT("ERR_UNAUTHORIZED"))
        Base = TEXT("[MAT KET NOI] Phiên đăng nhập hoặc phiên nhân vật đã hết hạn. Vui lòng quay lại màn hình Đăng nhập.");
    else if (ErrorCode == TEXT("ERR_CHARACTER_ALREADY_ACTIVE"))
        Base = TEXT("[THIEU DIEU KIEN] Nhân vật đang hoạt động ở một phiên khác.");
    else if (ErrorCode == TEXT("ERR_RESPAWN_COOLDOWN"))
        Base = TEXT("[THIEU DIEU KIEN] Đang chờ hết 5 giây trước khi có thể hồi sinh tại Checkpoint.");
    else if (ErrorCode == TEXT("ERR_ALREADY_IN_PARTY"))
        Base = TEXT("[TO DOI] Nhân vật hiện đã thuộc một tổ đội khác.");
    else if (ErrorCode == TEXT("ERR_NOT_IN_PARTY"))
        Base = TEXT("[TO DOI] Bạn hiện không thuộc tổ đội nào.");
    else if (ErrorCode == TEXT("ERR_NOT_PARTY_LEADER"))
        Base = TEXT("[TO DOI] Chỉ trưởng nhóm mới có quyền thực hiện thao tác này.");
    else if (ErrorCode == TEXT("ERR_PARTY_FULL"))
        Base = TEXT("[TO DOI] Tổ đội đã đủ tối đa 4 thành viên.");
    else if (ErrorCode == TEXT("ERR_PARTY_INVITE_NOT_FOUND"))
        Base = TEXT("[TO DOI] Lời mời tổ đội không tồn tại hoặc đã hết hạn.");
    else if (ErrorCode == TEXT("ERR_SOLO_REQUIRES_NO_PARTY"))
        Base = TEXT("[TO DOI] Bản cốt truyện một người yêu cầu rời tổ đội trước khi vào.");
    else if (ErrorCode == TEXT("ERR_RATE_LIMITED"))
        Base = TEXT("[TO DOI] Gửi lời mời quá nhanh — vui lòng chờ giây lát.");
    else if (ErrorCode == TEXT("ERR_IN_PVP_QUEUE"))
        Base = TEXT("[HANG CHO PVP] Không thể thực hiện khi đang ở trong hàng chờ PvP 1v1.");
    else if (ErrorCode == TEXT("ERR_INSTANCE_ALREADY_ACTIVE"))
        Base = TEXT("[PHIEN INSTANCE] Nhân vật đang có một phiên Dungeon hoặc PvP chưa kết thúc.");
    else if (ErrorCode == TEXT("ERR_INSTANCE_MISMATCH"))
        Base = TEXT("[PHIEN INSTANCE] Join Ticket không khớp phiên Dungeon/PvP đang hoạt động.");
    else if (ErrorCode == TEXT("ERR_NO_GAME_SERVER_AVAILABLE"))
        Base = TEXT("[PHIEN INSTANCE] Hiện chưa có máy chủ Dungeon/PvP sẵn sàng.");
    else if (ErrorCode == TEXT("ERR_REVIVE_BOSS_LOCKED"))
        Base = TEXT("[KHONG THE CUU] Không thể cứu đồng đội khi đang giao tranh Boss.");
    else if (ErrorCode == TEXT("ERR_REVIVE_INTERRUPTED"))
        Base = TEXT("[KHONG THE CUU] Quá trình cứu đồng đội bị ngắt do sát thương hoặc di chuyển.");
    else if (ErrorCode == TEXT("ERR_FORBIDDEN_IN_PVP"))
        Base = TEXT("[CAM TRONG PVP] Không thể dùng trang bị ngoài trận, nâng bậc hay vật phẩm trong đấu trường PvP.");
    else if (!RawDetail.IsEmpty())
        Base = FString::Printf(TEXT("[LOI] %s"), *Sanitize(RawDetail));
    else
        Base = FString::Printf(TEXT("[LOI] Thao tác không thành công (%s)."), *Sanitize(ErrorCode));

    return Sanitize(Base);
}
}
