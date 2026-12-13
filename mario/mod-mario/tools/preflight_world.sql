-- Read only. Run before applying world SQL on a fresh installation.
SELECT `entry`,`name`,`ScriptName` FROM `creature_template` WHERE `entry`=900100;
SELECT `spell_id`,`ScriptName` FROM `spell_script_names` WHERE ABS(`spell_id`) BETWEEN 90000 AND 90131;
SELECT `SpellId` FROM `spell_proc` WHERE ABS(`SpellId`) BETWEEN 90000 AND 90131;
SELECT `ID` FROM `spell_dbc` WHERE `ID` BETWEEN 90000 AND 90131;
-- Must be empty before applying 01_mario_gear.sql (unless already installed).
SELECT entry,name FROM item_template WHERE entry BETWEEN 910000 AND 914031;
SELECT `spell_id`,`ScriptName` FROM `spell_script_names` WHERE `ScriptName` IN ('spell_mario_active','spell_mario_damage','spell_mario_defense_aura','spell_mario_frog_aura','spell_mario_metal_aura','spell_mario_threat_aura');
SELECT `CreatureID`,`Idx`,`CreatureDisplayID` FROM `creature_template_model` WHERE `CreatureID`=900100;
