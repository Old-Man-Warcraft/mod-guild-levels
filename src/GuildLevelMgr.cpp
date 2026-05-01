/*
 * mod-guild-levels — guild XP / level persistence.
 */

#include "GuildLevelMgr.h"
#include "GuildLevelsAddonComm.h"
#include "GuildLevelsConfig.h"
#include "GuildPerks.h"
#include "DatabaseEnv.h"
#include "Guild.h"
#include "GuildMgr.h"
#include "Log.h"
#include "Player.h"
#include "SpellMgr.h"
#include <ctime>

GuildLevelMgr* GuildLevelMgr::instance()
{
    static GuildLevelMgr inst;
    return &inst;
}

void GuildLevelMgr::UpdateTemporarySpell(Player* player, uint32 spellId, bool shouldHave)
{
    if (!player || !spellId)
        return;

    if (!shouldHave || !sSpellMgr->GetSpellInfo(spellId))
    {
        player->removeSpell(spellId, SPEC_MASK_ALL, true);
        return;
    }

    if (!player->HasSpell(spellId))
        player->learnSpell(spellId, true);
}

void GuildLevelMgr::EnsureProgressRow(uint32 guildId)
{
    if (!guildId)
        return;

    CharacterDatabase.DirectExecute(
        "INSERT INTO guild_progress (guildid) VALUES ({}) "
        "ON DUPLICATE KEY UPDATE guildid = guildid",
        guildId);
}

void GuildLevelMgr::DeleteProgress(uint32 guildId)
{
    CharacterDatabase.DirectExecute("DELETE FROM guild_progress WHERE guildid = {}", guildId);
    _cache.erase(guildId);
}

void GuildLevelMgr::InvalidateCache(uint32 guildId)
{
    _cache.erase(guildId);
}

uint8 GuildLevelMgr::MaxGuildLevel()
{
    return GuildPerks::MAX_GUILD_LEVEL;
}

uint64 GuildLevelMgr::CumulativeXpForLevel(uint8 targetLevel)
{
    if (targetLevel <= 1)
        return 0;

    uint64 total = 0;
    for (uint8 L = 1; L < targetLevel; ++L)
        total += 4000ull * uint64(L) * uint64(L);
    return total;
}

uint8 GuildLevelMgr::LevelFromTotalXp(uint64 xp)
{
    uint8 level = 1;
    while (level < MaxGuildLevel())
    {
        if (xp < CumulativeXpForLevel(level + 1))
            break;
        ++level;
    }
    return level;
}

uint64 GuildLevelMgr::MaxStorableXp()
{
    return CumulativeXpForLevel(MaxGuildLevel() + 1) - 1;
}

bool GuildLevelMgr::ApplyCalendarResets(GuildProgressState& st, uint32 dayIndex, uint32 weekIndex)
{
    bool changed = false;
    if (st.lastDailyReset != dayIndex)
    {
        st.todayXp = 0;
        st.lastDailyReset = dayIndex;
        changed = true;
    }

    if (st.lastWeeklyReset != weekIndex)
    {
        st.weekXp = 0;
        st.lastWeeklyReset = weekIndex;
        changed = true;
    }
    return changed;
}

bool GuildLevelMgr::LoadProgress(uint32 guildId, GuildProgressState& out)
{
    if (!guildId)
        return false;

    if (auto itr = _cache.find(guildId); itr != _cache.end())
    {
        out = itr->second;
        return true;
    }

    for (uint8 attempt = 0; attempt < 2; ++attempt)
    {
        if (QueryResult r = CharacterDatabase.Query(
                "SELECT xp, level, today_xp, week_xp, last_daily_reset, last_weekly_reset "
                "FROM guild_progress WHERE guildid = {}",
                guildId))
        {
            Field* f = r->Fetch();
            out.xp = f[0].Get<uint64>();
            uint8 const dbLevel = f[1].Get<uint8>();
            out.todayXp = f[2].Get<uint32>();
            out.weekXp = f[3].Get<uint32>();
            out.lastDailyReset = f[4].Get<uint32>();
            out.lastWeeklyReset = f[5].Get<uint32>();

            time_t const now = time(nullptr);
            uint32 const dayIndex = uint32(now / 86400);
            uint32 const weekIndex = uint32(now / (86400 * 7));
            bool const resetChanged = ApplyCalendarResets(out, dayIndex, weekIndex);

            uint8 const computed = LevelFromTotalXp(out.xp);
            out.level = computed;

            if (resetChanged || computed != dbLevel)
                SaveProgress(guildId, out);
            else
                _cache[guildId] = out;
            return true;
        }

        if (attempt == 0)
            EnsureProgressRow(guildId);
    }

    LOG_WARN("module", "GuildLevels: unable to load progress row for guild {}.", guildId);
    return false;
}

void GuildLevelMgr::SaveProgress(uint32 guildId, GuildProgressState const& st)
{
    CharacterDatabase.DirectExecute(
        "UPDATE guild_progress SET xp={}, level={}, today_xp={}, week_xp={}, "
        "last_daily_reset={}, last_weekly_reset={} WHERE guildid={}",
        st.xp, st.level, st.todayXp, st.weekXp, st.lastDailyReset, st.lastWeeklyReset,
        guildId);
    _cache[guildId] = st;
}

void GuildLevelMgr::AddGuildXP(uint32 guildId, uint32 amount, Player const* /*contributor*/)
{
    if (!guildId || !amount || !sGuildLevelsConfig->Enable())
        return;

    Guild* guild = sGuildMgr->GetGuildById(guildId);
    if (!guild)
        return;

    GuildProgressState st{};
    if (!LoadProgress(guildId, st))
        return;

    time_t const now = time(nullptr);
    uint32 const dayIndex = uint32(now / 86400);
    uint32 const weekIndex = uint32(now / (86400 * 7));
    if (ApplyCalendarResets(st, dayIndex, weekIndex))
        SaveProgress(guildId, st);

    uint32 add = amount;
    uint32 const dailyCap = sGuildLevelsConfig->DailyXpCap();
    if (dailyCap && st.todayXp < dailyCap)
    {
        uint32 const room = dailyCap - st.todayXp;
        if (add > room)
            add = room;
    }
    else if (dailyCap)
        add = 0;

    uint32 const weeklyCap = sGuildLevelsConfig->WeeklyXpCap();
    if (weeklyCap && add)
    {
        if (st.weekXp < weeklyCap)
        {
            uint32 const room = weeklyCap - st.weekXp;
            if (add > room)
                add = room;
        }
        else
            add = 0;
    }

    if (!add)
        return;

    uint8 const oldLevel = st.level;
    uint64 const cap = MaxStorableXp();
    uint64 newXp = st.xp + add;
    if (newXp > cap)
        newXp = cap;

    st.todayXp += add;
    st.weekXp += add;
    st.xp = newXp;
    st.level = LevelFromTotalXp(st.xp);

    SaveProgress(guildId, st);

    if (st.level > oldLevel)
    {
        std::string const msg = Acore::StringFormat(
            "Your guild has reached level {}!", uint32(st.level));
        guild->BroadcastToGuild(nullptr, false, msg);

        struct MountAuraRefresh
        {
            void operator()(Player* member) const
            {
                GuildLevelMgr::instance()->RefreshPlayerPerks(member);
            }
        } worker;
        guild->BroadcastWorker(worker);
        GuildLevelsAddonComm::BroadcastGuildId(guildId);
    }
}

void GuildLevelMgr::SetGuildXp(uint32 guildId, uint64 xp)
{
    if (!guildId)
        return;

    EnsureProgressRow(guildId);

    GuildProgressState st{};
    if (!LoadProgress(guildId, st))
        return;

    uint64 const cap = MaxStorableXp();
    st.xp = std::min(xp, cap);
    st.level = LevelFromTotalXp(st.xp);
    SaveProgress(guildId, st);

    if (Guild* guild = sGuildMgr->GetGuildById(guildId))
    {
        struct MountAuraRefresh
        {
            void operator()(Player* member) const
            {
                GuildLevelMgr::instance()->RefreshPlayerPerks(member);
            }
        } worker;
        guild->BroadcastWorker(worker);
    }

    GuildLevelsAddonComm::BroadcastGuildId(guildId);
}

void GuildLevelMgr::SetGuildLevel(uint32 guildId, uint8 level)
{
    if (!guildId)
        return;

    if (level < 1)
        level = 1;
    if (level > MaxGuildLevel())
        level = MaxGuildLevel();

    SetGuildXp(guildId, CumulativeXpForLevel(level));
}

void GuildLevelMgr::RefreshPlayerPerks(Player* player)
{
    if (!player)
        return;

    ClearGuildPerks(player);

    if (!player->GetGuildId() || !sGuildLevelsConfig->Enable())
        return;

    GuildProgressState st{};
    if (!LoadProgress(player->GetGuildId(), st))
        return;

    uint32 const mountSpellId = sGuildLevelsConfig->MountSpeedSpellId();
    if (mountSpellId && sSpellMgr->GetSpellInfo(mountSpellId)
        && GuildPerks::HasMountSpeedPerk(st.level))
        player->CastSpell(player, mountSpellId, true);

    UpdateTemporarySpell(player, sGuildLevelsConfig->MobileBankingSpellId(),
        GuildPerks::HasMobileBanking(st.level));

    UpdateTemporarySpell(player, sGuildLevelsConfig->MassResurrectionSpellId(),
        GuildPerks::HasMassResurrection(st.level));
}

void GuildLevelMgr::ClearGuildPerks(Player* player)
{
    if (!player)
        return;

    uint32 const mountSpellId = sGuildLevelsConfig->MountSpeedSpellId();
    if (mountSpellId)
        player->RemoveAurasDueToSpell(mountSpellId);

    UpdateTemporarySpell(player, sGuildLevelsConfig->MobileBankingSpellId(), false);
    UpdateTemporarySpell(player, sGuildLevelsConfig->MassResurrectionSpellId(), false);
}
