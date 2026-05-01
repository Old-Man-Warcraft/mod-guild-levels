/*
 * mod-guild-levels — addon channel payloads for the GuildLevels client addon.
 */

#include "GuildLevelsAddonComm.h"
#include "GuildLevelMgr.h"
#include "GuildLevelsConfig.h"
#include "GuildPerks.h"

#include "Guild.h"
#include "GuildMgr.h"
#include "Log.h"
#include "Player.h"
#include "SharedDefines.h"

#include <cstdio>
#include <cstring>

namespace GuildLevelsAddonComm
{
char const PREFIX[] = "GuildLevels";

static std::string SanitizeToken(std::string_view in)
{
    std::string o;
    o.reserve(in.size());
    for (unsigned char c : in)
    {
        if (c == '\t' || c == '\r' || c == '\n' || c == '|')
            o.push_back(' ');
        else if (c >= 32 && c < 127)
            o.push_back(char(c));
        else
            o.push_back('?');
    }
    if (o.size() > 48)
        o.resize(48);
    return o;
}

std::string BuildStateLine(uint32 guildId, std::string const& guildName, uint8 level, uint64 xp,
                           uint64 prevXp, uint64 nextXp, uint32 todayXp, uint32 weekXp)
{
    std::string const safe = SanitizeToken(guildName);
    char buf[256];
    int const n = snprintf(buf, sizeof(buf),
                           "%s\tSTATE\t%u\t%llu\t%llu\t%llu\t%u\t%u\t%u\t%s",
                           PREFIX,
                           uint32(level),
                           (unsigned long long)xp,
                           (unsigned long long)prevXp,
                           (unsigned long long)nextXp,
                           todayXp,
                           weekXp,
                           guildId,
                           safe.c_str());
    if (n <= 0 || static_cast<size_t>(n) >= sizeof(buf))
        return std::string(PREFIX).append("\tSTATE\t0\t0\t0\t0\t0\t0\t0\t0\t?");
    return std::string(buf, static_cast<size_t>(n));
}

void SendClear(Player* player)
{
    if (!player || !sGuildLevelsConfig->AddonSync())
        return;

    std::string const line = std::string(PREFIX).append("\tCLEAR");
    if (line.size() > 255)
        return;

    player->Whisper(line, LANG_ADDON, player);
}

void SendSnapshot(Player* player)
{
    if (!player || !sGuildLevelsConfig->AddonSync())
        return;

    if (!player->GetGuildId())
    {
        SendClear(player);
        return;
    }

    Guild* guild = sGuildMgr->GetGuildById(player->GetGuildId());
    if (!guild)
    {
        SendClear(player);
        return;
    }

    GuildProgressState st{};
    if (!sGuildLevelMgr->LoadProgress(guild->GetId(), st))
    {
        SendClear(player);
        return;
    }

    uint64 const prevXp = GuildLevelMgr::CumulativeXpForLevel(st.level);
    uint64 nextXp = 0;
    if (st.level < GuildLevelMgr::MaxGuildLevel())
        nextXp = GuildLevelMgr::CumulativeXpForLevel(st.level + 1);
    else
        nextXp = st.xp;

    std::string const line = BuildStateLine(guild->GetId(), guild->GetName(), st.level, st.xp, prevXp, nextXp,
                                            st.todayXp, st.weekXp);

    if (line.size() > 255)
    {
        LOG_ERROR("module", "GuildLevels: addon STATE line exceeded 255 bytes; skipping.");
        return;
    }

    player->Whisper(line, LANG_ADDON, player);
}

void BroadcastToGuild(Guild* guild)
{
    if (!guild || !sGuildLevelsConfig->AddonSync())
        return;

    struct Sender
    {
        void operator()(Player* p) const { SendSnapshot(p); }
    } sender;
    guild->BroadcastWorker(sender);
}

void BroadcastGuildId(uint32 guildId)
{
    if (!guildId)
        return;

    if (Guild* g = sGuildMgr->GetGuildById(guildId))
        BroadcastToGuild(g);
}
} // namespace GuildLevelsAddonComm
