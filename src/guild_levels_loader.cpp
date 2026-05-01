// mod-guild-levels — module entry (Addmod_guild_levelsScripts naming from CMake).

#include "Log.h"
#include "ScriptMgr.h"

void AddSC_guild_levels_scripts();
void AddSC_guild_levels_commands();

void Addmod_guild_levelsScripts()
{
    LOG_INFO("module", "GuildLevels: registering scripts");
    AddSC_guild_levels_scripts();
    AddSC_guild_levels_commands();
}
