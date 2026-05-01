-- mod-guild-levels: guild XP / level progression (acore_characters)
SET NAMES utf8mb4;

CREATE TABLE IF NOT EXISTS `guild_progress` (
  `guildid` int unsigned NOT NULL,
  `xp` bigint unsigned NOT NULL DEFAULT '0',
  `level` tinyint unsigned NOT NULL DEFAULT '1',
  `today_xp` int unsigned NOT NULL DEFAULT '0',
  `week_xp` int unsigned NOT NULL DEFAULT '0',
  `last_daily_reset` int unsigned NOT NULL DEFAULT '0',
  `last_weekly_reset` int unsigned NOT NULL DEFAULT '0',
  PRIMARY KEY (`guildid`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci
COMMENT='mod-guild-levels progression';

INSERT INTO `guild_progress` (`guildid`, `xp`, `level`, `today_xp`, `week_xp`, `last_daily_reset`, `last_weekly_reset`)
SELECT g.`guildid`, 0, 1, 0, 0, 0, 0
FROM `guild` g
LEFT JOIN `guild_progress` gp ON gp.`guildid` = g.`guildid`
WHERE gp.`guildid` IS NULL;
