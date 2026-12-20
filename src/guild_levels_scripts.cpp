/*
 * mod-guild-levels — World, Guild, and Player hooks.
 */

#include "Creature.h"
#include "DatabaseEnv.h"
#include "Duration.h"
#include "Group.h"
#include "Guild.h"
#include "GuildLevelMgr.h"
#include "GuildLevelsAddonComm.h"
#include "GuildLevelsConfig.h"
#include "GuildMgr.h"
#include "GuildPerks.h"
#include "Log.h"
#include "Object.h"
#include "Player.h"
#include "ScriptDefines/GuildScript.h"
#include "ScriptDefines/PlayerScript.h"
#include "ScriptDefines/WorldScript.h"
#include "ScriptMgr.h"
#include "SharedDefines.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "World.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace
{
using PlayerKey = ObjectGuid::LowType;

constexpr float MASS_RESURRECTION_RADIUS = 100.0f;
constexpr float MASS_RESURRECTION_HEALTH_PCT = 35.0f;

std::unordered_map<PlayerKey, uint32> sPendingCashFlowLoot;
std::unordered_map<PlayerKey, uint8> sPendingReinforceRestore;
std::unordered_set<PlayerKey> sWorkingOvertimeGuard;

PlayerKey GetPlayerKey(Player const* player)
{
    return player ? player->GetGUID().GetCounter() : 0;
}

bool LoadGuildProgress(Player* player, GuildProgressState& st)
{
    return sGuildLevelsConfig->Enable() && player && player->GetGuildId()
        && sGuildLevelMgr->LoadProgress(player->GetGuildId(), st);
}

bool InGuildGroup(Player const* player)
{
    if (!player || !player->GetGuildId())
        return false;

    Group const* grp = player->GetGroup();
    if (!grp)
        return false;

    uint32 const gid = player->GetGuildId();
    for (GroupReference const* ref = grp->GetFirstMember(); ref; ref = ref->next())
    {
        Player const* m = ref->GetSource();
        if (!m || m == player)
            continue;
        if (m->GetGuildId() == gid)
            return true;
    }
    return false;
}

bool ShouldBoostGuildReputation(ReputationSource source)
{
    switch (source)
    {
        case REPUTATION_SOURCE_KILL:
        case REPUTATION_SOURCE_QUEST:
        case REPUTATION_SOURCE_DAILY_QUEST:
        case REPUTATION_SOURCE_WEEKLY_QUEST:
        case REPUTATION_SOURCE_MONTHLY_QUEST:
        case REPUTATION_SOURCE_REPEATABLE_QUEST:
            return true;
        default:
            return false;
    }
}

float CashFlowLootPct(uint8 guildLevel)
{
    uint8 const rank = GuildPerks::CashFlowRank(guildLevel);
    if (!rank)
        return 0.0f;

    return rank >= 2 ? sGuildLevelsConfig->CashFlowLootPct2()
                     : sGuildLevelsConfig->CashFlowLootPct1();
}

void QueueGuildCashFlowLoot(Player* player, Loot* loot)
{
    if (!player || !loot || !loot->gold || !player->GetGuildId())
        return;

    ObjectGuid const lootGuid = player->GetLootGUID();
    if (!lootGuid.IsCreatureOrVehicle())
        return;

    Creature* creature = player->GetMap()->GetCreature(lootGuid);
    if (!creature || creature->IsAlive())
        return;

    if (player->GetGroup())
    {
        std::vector<Player*> playersNear;
        for (GroupReference* itr = player->GetGroup()->GetFirstMember(); itr; itr = itr->next())
        {
            Player* member = itr->GetSource();
            if (!member)
                continue;

            if (player->IsAtLootRewardDistance(member))
                playersNear.push_back(member);
        }

        if (playersNear.empty())
            return;

        uint32 const goldPerPlayer = loot->gold / playersNear.size();
        if (!goldPerPlayer)
            return;

        for (Player* member : playersNear)
            sPendingCashFlowLoot[GetPlayerKey(member)] += goldPerPlayer;

        return;
    }

    sPendingCashFlowLoot[GetPlayerKey(player)] += loot->gold;
}

void ApplyGuildCashFlow(Player* player, uint32 lootedCopper)
{
    if (!player || !player->GetGuildId() || !lootedCopper)
        return;

    GuildProgressState st{};
    if (!LoadGuildProgress(player, st))
        return;

    float const pct = CashFlowLootPct(st.level);
    if (pct <= 0.0f)
        return;

    uint32 deposit = uint32(std::floor(double(lootedCopper) * pct));
    if (!deposit)
        return;

    Guild* guild = sGuildMgr->GetGuildById(player->GetGuildId());
    if (!guild)
        return;

    uint64 const guildBankMoney = guild->GetTotalBankMoney();
    if (guildBankMoney >= GUILD_BANK_MONEY_LIMIT)
        return;

    uint64 const remainingRoom = GUILD_BANK_MONEY_LIMIT - guildBankMoney;
    if (deposit > remainingRoom)
        deposit = uint32(remainingRoom);

    if (!deposit)
        return;

    CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
    if (!guild->ModifyBankMoney(trans, deposit, true))
        return;

    CharacterDatabase.CommitTransaction(trans);
}

void QueueReinforceRestore(Player* player)
{
    GuildProgressState st{};
    if (!LoadGuildProgress(player, st) || !GuildPerks::HasReinforce(st.level))
        return;

    sPendingReinforceRestore[GetPlayerKey(player)] = st.level;
}

void ApplyReinforceRestore(Player* player)
{
    if (!player)
        return;

    auto itr = sPendingReinforceRestore.find(GetPlayerKey(player));
    if (itr == sPendingReinforceRestore.end())
        return;

    uint8 const guildLevel = itr->second;
    sPendingReinforceRestore.erase(itr);

    if (player->HasPreventDurabilityLossAura())
        return;

    double const lossPct = sWorld->getRate(RATE_DURABILITY_LOSS_ON_DEATH) / 100.0;
    if (lossPct <= 0.0)
        return;

    for (uint8 slot = EQUIPMENT_SLOT_START; slot < EQUIPMENT_SLOT_END; ++slot)
    {
        Item* item = player->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
        if (!item)
            continue;

        uint32 const maxDurability = item->GetUInt32Value(ITEM_FIELD_MAXDURABILITY);
        if (!maxDurability)
            continue;

        uint32 lostPoints = uint32(maxDurability * lossPct);
        if (!lostPoints)
            lostPoints = 1;

        int32 const restorePoints = int32(GuildPerks::ReinforceRestorePoints(guildLevel, lostPoints));
        if (restorePoints > 0)
            player->DurabilityPointsLoss(item, -restorePoints);
    }
}

uint32 CountMassResurrectionTargets(Player* player)
{
    if (!player || !player->GetGuildId())
        return 0;

    Group const* group = player->GetGroup();
    if (!group)
        return 0;

    uint32 count = 0;
    uint32 const guildId = player->GetGuildId();
    for (GroupReference const* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == player)
            continue;

        if (member->GetGuildId() != guildId || member->IsAlive())
            continue;

        if (member->GetMap() != player->GetMap() || !member->IsWithinDistInMap(player, MASS_RESURRECTION_RADIUS))
            continue;

        ++count;
    }

    return count;
}
} // namespace

class GuildLevels_WorldScript : public WorldScript
{
public:
    GuildLevels_WorldScript()
        : WorldScript("GuildLevels_WorldScript",
                      { static_cast<uint16>(WORLDHOOK_ON_AFTER_CONFIG_LOAD) })
    {
    }

    void OnAfterConfigLoad(bool reload) override
    {
        sGuildLevelsConfig->Load(reload);
    }
};

class GuildLevels_GuildScript : public GuildScript
{
public:
    GuildLevels_GuildScript()
        : GuildScript("GuildLevels_GuildScript",
                      { static_cast<uint16>(GUILDHOOK_ON_CREATE),
                        static_cast<uint16>(GUILDHOOK_ON_DISBAND),
                        static_cast<uint16>(GUILDHOOK_ON_ADD_MEMBER),
                        static_cast<uint16>(GUILDHOOK_ON_REMOVE_MEMBER) })
    {
    }

    void OnCreate(Guild* guild, Player* /*leader*/, std::string const& /*name*/) override
    {
        if (!guild || !sGuildLevelsConfig->Enable())
            return;
        sGuildLevelMgr->EnsureProgressRow(guild->GetId());
    }

    void OnDisband(Guild* guild) override
    {
        if (!guild)
            return;
        sGuildLevelMgr->DeleteProgress(guild->GetId());
    }

    void OnAddMember(Guild* /*guild*/, Player* player, uint8& /*plRank*/) override
    {
        if (!player || !sGuildLevelsConfig->Enable())
            return;
        sGuildLevelMgr->RefreshPlayerPerks(player);
        if (sGuildLevelsConfig->AddonSync())
            GuildLevelsAddonComm::SendSnapshot(player);
    }

    void OnRemoveMember(Guild* /*guild*/, Player* player, bool /*isDisbanding*/, bool /*isKicked*/) override
    {
        if (!player)
            return;
        sGuildLevelMgr->ClearGuildPerks(player);
        if (sGuildLevelsConfig->AddonSync())
            GuildLevelsAddonComm::SendClear(player);
    }
};

class GuildLevels_PlayerScript : public PlayerScript
{
public:
    GuildLevels_PlayerScript()
        : PlayerScript("GuildLevels_PlayerScript",
                        { static_cast<uint16>(PLAYERHOOK_ON_PLAYER_JUST_DIED),
                          static_cast<uint16>(PLAYERHOOK_ON_PVP_KILL),
                          static_cast<uint16>(PLAYERHOOK_ON_PLAYER_KILLED_BY_CREATURE),
                          static_cast<uint16>(PLAYERHOOK_ON_MONEY_CHANGED),
                          static_cast<uint16>(PLAYERHOOK_ON_BEFORE_LOOT_MONEY),
                          static_cast<uint16>(PLAYERHOOK_ON_GIVE_EXP),
                          static_cast<uint16>(PLAYERHOOK_ON_GIVE_REPUTATION),
                          static_cast<uint16>(PLAYERHOOK_ON_LOGIN),
                          static_cast<uint16>(PLAYERHOOK_ON_UPDATE_SKILL),
                          static_cast<uint16>(PLAYERHOOK_ON_VICTIM_REWARD_AFTER),
                          static_cast<uint16>(PLAYERHOOK_CAN_PLAYER_USE_GUILD_CHAT) })
    {
    }

    void OnPlayerPVPKill(Player* /*killer*/, Player* killed) override
    {
        if (!killed || !sWorld->getBoolConfig(CONFIG_DURABILITY_LOSS_IN_PVP))
            return;

        QueueReinforceRestore(killed);
    }

    void OnPlayerKilledByCreature(Creature* /*killer*/, Player* killed) override
    {
        if (!killed || killed->InBattleground())
            return;

        QueueReinforceRestore(killed);
    }

    void OnPlayerJustDied(Player* player) override
    {
        ApplyReinforceRestore(player);
    }

    void OnPlayerBeforeLootMoney(Player* player, Loot* loot) override
    {
        if (!sGuildLevelsConfig->Enable())
            return;

        QueueGuildCashFlowLoot(player, loot);
    }

    void OnPlayerMoneyChanged(Player* player, int32& amount) override
    {
        if (!sGuildLevelsConfig->Enable() || !player || amount <= 0)
            return;

        auto itr = sPendingCashFlowLoot.find(GetPlayerKey(player));
        if (itr == sPendingCashFlowLoot.end())
            return;

        uint32 const lootedCopper = std::min<uint32>(itr->second, uint32(amount));
        if (!lootedCopper)
            return;

        itr->second -= lootedCopper;
        if (!itr->second)
            sPendingCashFlowLoot.erase(itr);

        ApplyGuildCashFlow(player, lootedCopper);
    }

    void OnPlayerGiveXP(Player* player, uint32& amount, Unit* /*victim*/, uint8 xpSource) override
    {
        if (!sGuildLevelsConfig->Enable() || !player->GetGuildId() || !amount)
            return;

        GuildProgressState st{};
        if (!sGuildLevelMgr->LoadProgress(player->GetGuildId(), st))
            return;

        uint32 contrib = 0;
        switch (xpSource)
        {
            case XPSOURCE_KILL:
            {
                float const ft = GuildPerks::FastTrackXpMultiplier(st.level);
                if (ft > 1.0001f)
                    amount = uint32(float(amount) * ft);

                contrib = uint32(float(amount) * sGuildLevelsConfig->XpFromKillPlayerXpPct());
                contrib += sGuildLevelsConfig->XpKillBonusFlat();
                break;
            }
            case XPSOURCE_QUEST:
            case XPSOURCE_QUEST_DF:
            {
                float const ft = GuildPerks::FastTrackXpMultiplier(st.level);
                if (ft > 1.0001f)
                    amount = uint32(float(amount) * ft);

                contrib = uint32(float(amount) * sGuildLevelsConfig->XpFromQuestPlayerXpPct());
                break;
            }
            case XPSOURCE_EXPLORE:
                contrib = sGuildLevelsConfig->XpExploreFlat();
                break;
            default:
                break;
        }

        if (!contrib)
            return;

        if (InGuildGroup(player))
            contrib = uint32(float(contrib) * 1.25f);

        sGuildLevelMgr->AddGuildXP(player->GetGuildId(), contrib, player);
    }

    void OnPlayerGiveReputation(Player* player, int32 /*factionId*/, float& amount,
                                ReputationSource repSource) override
    {
        if (!sGuildLevelsConfig->Enable() || !player->GetGuildId())
            return;

        if (amount <= 0.f || !ShouldBoostGuildReputation(repSource))
            return;

        GuildProgressState st{};
        if (!sGuildLevelMgr->LoadProgress(player->GetGuildId(), st))
            return;

        float const m = GuildPerks::ReputationMultiplier(st.level);
        if (m > 1.0001f)
            amount *= m;
    }

    void OnPlayerLogin(Player* player) override
    {
        if (!sGuildLevelsConfig->Enable() || !player)
            return;

        if (player->GetGuildId())
            sGuildLevelMgr->RefreshPlayerPerks(player);
        else
            sGuildLevelMgr->ClearGuildPerks(player);

        if (sGuildLevelsConfig->AddonSync())
        {
            if (player->GetGuildId())
                GuildLevelsAddonComm::SendSnapshot(player);
            else
                GuildLevelsAddonComm::SendClear(player);
        }
    }

    void OnPlayerUpdateSkill(Player* player, uint32 skillId, uint32 /*value*/, uint32 max,
                             uint32 step, uint32 newValue) override
    {
        if (!player || !step || !IsProfessionSkill(skillId))
            return;

        PlayerKey const playerKey = GetPlayerKey(player);
        if (sWorkingOvertimeGuard.erase(playerKey))
            return;

        GuildProgressState st{};
        if (!LoadGuildProgress(player, st) || !GuildPerks::HasWorkingOvertime(st.level))
            return;

        if (newValue >= max || urand(1, 100) > 10)
            return;

        sWorkingOvertimeGuard.insert(playerKey);
        player->UpdateSkill(skillId, step);
    }

    bool OnPlayerCanUseChat(Player* player, uint32 type, uint32 language, std::string& msg,
                            Guild* guild) override
    {
        if (!sGuildLevelsConfig->Enable() || !sGuildLevelsConfig->AddonSync())
            return true;

        if (type != CHAT_MSG_GUILD || language != static_cast<uint32>(LANG_ADDON) || !player || !guild)
            return true;

        static constexpr std::string_view header = "GuildLevels\t";
        if (msg.size() < header.size())
            return true;

        if (!std::equal(header.begin(), header.end(), msg.begin()))
            return true;

        std::string_view const tail(msg.c_str() + header.size(), msg.size() - header.size());
        if (tail == "PULL" || tail == "REFRESH")
        {
            GuildLevelsAddonComm::SendSnapshot(player);
            return false;
        }

        return true;
    }

    void OnPlayerVictimRewardAfter(Player* player, Player* /*victim*/, uint32& /*killer_title*/,
                                   int32& /*victim_rank*/, float& honor_f) override
    {
        if (!sGuildLevelsConfig->Enable() || !player->GetGuildId() || honor_f <= 0.f)
            return;

        GuildProgressState st{};
        if (!sGuildLevelMgr->LoadProgress(player->GetGuildId(), st))
            return;

        honor_f *= GuildPerks::HonorMultiplier(st.level);
    }
};

class spell_guild_levels_mobile_banking : public SpellScript
{
    PrepareSpellScript(spell_guild_levels_mobile_banking);

    SpellCastResult CheckCast()
    {
        Player* player = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        if (!player || !player->GetGuildId())
            return SPELL_FAILED_CANT_DO_THAT_RIGHT_NOW;

        if (player->IsInCombat())
            return SPELL_FAILED_AFFECTING_COMBAT;

        GuildProgressState st{};
        if (!LoadGuildProgress(player, st) || !GuildPerks::HasMobileBanking(st.level))
            return SPELL_FAILED_SPELL_UNAVAILABLE;

        if (!sGuildLevelsConfig->MobileBankingGameObjectEntry())
            return SPELL_FAILED_SPELL_UNAVAILABLE;

        return SPELL_CAST_OK;
    }

    void HandleAfterCast()
    {
        Player* player = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        if (!player)
            return;

        float const distance = 2.5f;
        float const x = player->GetPositionX() + distance * std::cos(player->GetOrientation());
        float const y = player->GetPositionY() + distance * std::sin(player->GetOrientation());
        float const z = player->GetPositionZ();
        float const o = player->GetOrientation();

        Milliseconds const duration{sGuildLevelsConfig->MobileBankingDurationMs()};
        player->SummonGameObject(
            sGuildLevelsConfig->MobileBankingGameObjectEntry(),
            x, y, z, o,
            0.0f, 0.0f, 0.0f, 0.0f,
            static_cast<uint32>(std::chrono::ceil<Seconds>(duration).count()));
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_guild_levels_mobile_banking::CheckCast);
        AfterCast += SpellCastFn(spell_guild_levels_mobile_banking::HandleAfterCast);
    }
};

class spell_guild_levels_mass_resurrection : public SpellScript
{
    PrepareSpellScript(spell_guild_levels_mass_resurrection);

    SpellCastResult CheckCast()
    {
        Player* player = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        if (!player || !player->GetGuildId())
            return SPELL_FAILED_CANT_DO_THAT_RIGHT_NOW;

        if (player->IsInCombat())
            return SPELL_FAILED_AFFECTING_COMBAT;

        GuildProgressState st{};
        if (!LoadGuildProgress(player, st) || !GuildPerks::HasMassResurrection(st.level))
            return SPELL_FAILED_SPELL_UNAVAILABLE;

        if (!CountMassResurrectionTargets(player))
            return SPELL_FAILED_NO_VALID_TARGETS;

        return SPELL_CAST_OK;
    }

    void HandleAfterCast()
    {
        Player* player = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        if (!player || !player->GetGuildId())
            return;

        Group const* group = player->GetGroup();
        if (!group)
            return;

        uint32 const guildId = player->GetGuildId();
        for (GroupReference const* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member == player)
                continue;

            if (member->GetGuildId() != guildId || member->IsAlive())
                continue;

            if (member->GetMap() != player->GetMap() || !member->IsWithinDistInMap(player, MASS_RESURRECTION_RADIUS))
                continue;

            member->ResurrectPlayer(MASS_RESURRECTION_HEALTH_PCT / 100.0f, false);
            member->SpawnCorpseBones();
        }
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_guild_levels_mass_resurrection::CheckCast);
        AfterCast += SpellCastFn(spell_guild_levels_mass_resurrection::HandleAfterCast);
    }
};

void AddSC_guild_levels_scripts()
{
    new GuildLevels_WorldScript();
    new GuildLevels_GuildScript();
    new GuildLevels_PlayerScript();
    RegisterSpellScript(spell_guild_levels_mobile_banking);
    RegisterSpellScript(spell_guild_levels_mass_resurrection);
}
