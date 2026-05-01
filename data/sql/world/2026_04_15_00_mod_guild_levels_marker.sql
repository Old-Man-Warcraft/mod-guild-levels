-- mod-guild-levels (acore_world): self-contained world content for guild perk spells.

DELETE FROM `spell_script_names` WHERE `spell_id` IN (80000012, 80000013);
INSERT INTO `spell_script_names` (`spell_id`, `ScriptName`) VALUES
(80000012, 'spell_guild_levels_mobile_banking'),
(80000013, 'spell_guild_levels_mass_resurrection');

DELETE FROM `spell_dbc` WHERE `Id` IN (80000011, 80000012, 80000013);
INSERT INTO `spell_dbc` (
	`Id`, `Attributes`, `Targets`, `CastingTimeIndex`, `ProcChance`, `RangeIndex`,
	`EquippedItemClass`, `Effect_1`, `EffectBasePoints_1`, `ImplicitTargetA_1`,
	`EffectAura_1`, `Name_Lang_enUS`, `Description_Lang_enUS`, `AuraDescription_Lang_enUS`,
	`EffectBonusMultiplier_1`, `EffectBonusMultiplier_2`, `EffectBonusMultiplier_3`
) VALUES
(80000011, 0, 0, 1, 101, 1, -1, 6, 9, 1, 32, 'Mount Up', 'Guild perk: increases mounted movement speed by 10%.', 'Mounted movement speed increased by 10%.', 1, 1, 1),
(80000012, 0, 0, 1, 101, 1, -1, 77, 0, 1, 0, 'Mobile Banking', 'Summons a temporary guild bank for your guild.', '', 1, 1, 1),
(80000013, 0, 0, 1, 101, 1, -1, 77, 0, 1, 0, 'Mass Resurrection', 'Resurrects nearby dead guild group members.', '', 1, 1, 1);

DELETE FROM `gameobject_template` WHERE `entry` = 80000020;
INSERT INTO `gameobject_template` (
	`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
	`Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`,
	`Data9`, `Data10`, `Data11`, `Data12`, `Data13`, `Data14`, `Data15`, `Data16`,
	`Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`, `Data23`, `AIName`,
	`ScriptName`, `VerifiedBuild`
) VALUES
(80000020, 34, 333, 'Guild Mobile Banker', '', '', '', 1,
0, 0, 0, 0, 0, 0, -1, 0, 0,
0, 0, 0, 0, 0, 0, 0, 0,
0, 0, 0, 0, 0, 0, 0, '',
'', 0);
