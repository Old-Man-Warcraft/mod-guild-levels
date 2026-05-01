/*
 * mod-guild-levels — push guild progression to the stock client via whispered
 * LANG_ADDON payloads (no AIO required). Companion addon: client_addon/GuildLevels/
 */

#ifndef MOD_GUILD_LEVELS_ADDON_COMM_H_
#define MOD_GUILD_LEVELS_ADDON_COMM_H_

#include "Define.h"
#include <string>

class Guild;
class Player;

namespace GuildLevelsAddonComm
{
// Whisper self LANG_ADDON lines: PREFIX\tSTATE\t... or PREFIX\tCLEAR
void SendSnapshot(Player* player);
void SendClear(Player* player);

// Push snapshot to every online member (after level-up / GM setxp, etc.).
void BroadcastToGuild(Guild* guild);
void BroadcastGuildId(uint32 guildId);

[[nodiscard]] std::string BuildStateLine(uint32 guildId, std::string const& guildName,
                                         uint8 level, uint64 xp, uint64 prevXp, uint64 nextXp,
                                         uint32 todayXp, uint32 weekXp);
} // namespace GuildLevelsAddonComm

#endif
