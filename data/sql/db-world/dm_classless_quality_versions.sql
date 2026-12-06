-- mod-dungeon-master (classless fork): quality versions of the classless gear
--
-- mod-classless-wildcard's gear has ONE quality per level band: levels 1-20
-- green, 21-60 blue, 61-80 epic. Dungeon Master rolls a quality for every
-- reward and loot drop, so each classless gear piece gets the two qualities
-- it lacks: every band then has green, blue and epic versions of every piece.
--
-- Strength by quality, relative to green: green 1.00, blue 1.25, epic 1.50.
-- A version is the original scaled by (its quality / the original's quality):
-- stats, armour, resistances, block, weapon damage, item level and prices.
-- Required level, item type, model, spells and everything else are copied.
-- Names stay the same; the quality colour tells them apart. Disenchanting
-- follows a disenchantable stock item: the same quality at or below the
-- version's item level; if there is none (stock epics start at item level
-- 36), a blue one at or below it; failing that, the nearest of the same
-- quality above it. DisenchantID and RequiredDisenchantSkill always come from
-- the same stock item, and never from one that cannot be disenchanted
-- (RequiredDisenchantSkill -1).
--
-- Entry of a version = original entry + 10000 * (quality - 1):
--   green 1000200-1000999, blue 1010200-1010999, epic 1020200-1020999
--   (originals 990200-990999). Stable, so items players own stay valid when
--   this file is applied again.
--
-- Only Dungeon Master hands these out; the classless module's vendor and world
-- drops keep the originals. Heirlooms (Quality 7) are not copied.
--
-- Re-run after the classless module changes its items: the updater re-applies
-- this file only when THIS file changes. To force it, run
--   DELETE FROM updates WHERE name = 'dm_classless_quality_versions.sql';
-- on the world database and restart the worldserver.

DELETE FROM `item_template` WHERE `entry` BETWEEN 1000200 AND 1020999;

DROP TEMPORARY TABLE IF EXISTS `dm_cl_versions`;
CREATE TEMPORARY TABLE `dm_cl_versions` LIKE `item_template`;

-- version entry -> the stock item its disenchanting is copied from
DROP TEMPORARY TABLE IF EXISTS `dm_cl_de_source`;
CREATE TEMPORARY TABLE `dm_cl_de_source` (
    `entry`  INT UNSIGNED NOT NULL PRIMARY KEY,
    `source` INT UNSIGNED NULL
);

DROP PROCEDURE IF EXISTS `dm_cl_make_quality`;
DELIMITER //
CREATE PROCEDURE `dm_cl_make_quality`(IN target TINYINT UNSIGNED)
BEGIN
    DECLARE targetMult DOUBLE DEFAULT 1.0;
    SET targetMult = CASE target WHEN 3 THEN 1.25 WHEN 4 THEN 1.50 ELSE 1.00 END;

    DELETE FROM `dm_cl_versions`;

    -- every classless weapon and armour piece that is not already this quality
    INSERT INTO `dm_cl_versions`
        SELECT * FROM `item_template`
        WHERE `entry` BETWEEN 990200 AND 990999
          AND `class` IN (2, 4)
          AND `Quality` BETWEEN 2 AND 4
          AND `Quality` <> target;

    -- scale by target / original; the original's multiplier comes from the
    -- join, so it is fixed before anything on the row changes
    UPDATE `dm_cl_versions` v
    JOIN (SELECT 2 AS q, 1.00 AS m UNION ALL SELECT 3, 1.25 UNION ALL SELECT 4, 1.50) o
      ON o.q = v.`Quality`
    SET v.`stat_value1`  = ROUND(v.`stat_value1`  * targetMult / o.m),
        v.`stat_value2`  = ROUND(v.`stat_value2`  * targetMult / o.m),
        v.`stat_value3`  = ROUND(v.`stat_value3`  * targetMult / o.m),
        v.`stat_value4`  = ROUND(v.`stat_value4`  * targetMult / o.m),
        v.`stat_value5`  = ROUND(v.`stat_value5`  * targetMult / o.m),
        v.`stat_value6`  = ROUND(v.`stat_value6`  * targetMult / o.m),
        v.`stat_value7`  = ROUND(v.`stat_value7`  * targetMult / o.m),
        v.`stat_value8`  = ROUND(v.`stat_value8`  * targetMult / o.m),
        v.`stat_value9`  = ROUND(v.`stat_value9`  * targetMult / o.m),
        v.`stat_value10` = ROUND(v.`stat_value10` * targetMult / o.m),
        v.`dmg_min1`     = ROUND(v.`dmg_min1` * targetMult / o.m, 1),
        v.`dmg_max1`     = ROUND(v.`dmg_max1` * targetMult / o.m, 1),
        v.`dmg_min2`     = ROUND(v.`dmg_min2` * targetMult / o.m, 1),
        v.`dmg_max2`     = ROUND(v.`dmg_max2` * targetMult / o.m, 1),
        v.`armor`        = ROUND(v.`armor`      * targetMult / o.m),
        v.`holy_res`     = ROUND(v.`holy_res`   * targetMult / o.m),
        v.`fire_res`     = ROUND(v.`fire_res`   * targetMult / o.m),
        v.`nature_res`   = ROUND(v.`nature_res` * targetMult / o.m),
        v.`frost_res`    = ROUND(v.`frost_res`  * targetMult / o.m),
        v.`shadow_res`   = ROUND(v.`shadow_res` * targetMult / o.m),
        v.`arcane_res`   = ROUND(v.`arcane_res` * targetMult / o.m),
        v.`block`        = ROUND(v.`block`      * targetMult / o.m),
        v.`ItemLevel`    = GREATEST(1, ROUND(v.`ItemLevel` * targetMult / o.m)),
        v.`BuyPrice`     = ROUND(v.`BuyPrice`   * targetMult / o.m),
        v.`SellPrice`    = ROUND(v.`SellPrice`  * targetMult / o.m);

    UPDATE `dm_cl_versions`
    SET `entry` = `entry` + 10000 * (target - 1),
        `Quality` = target;

    -- which disenchantable stock item each version copies its disenchanting from
    DELETE FROM `dm_cl_de_source`;
    INSERT INTO `dm_cl_de_source` (`entry`, `source`)
    SELECT v.`entry`, COALESCE(
        -- same quality, at or below this item level
        (SELECT s.`entry` FROM `item_template` s
         WHERE s.`Quality` = v.`Quality` AND s.`class` IN (2, 4) AND s.`entry` < 900000
           AND s.`DisenchantID` > 0 AND s.`RequiredDisenchantSkill` > 0
           AND s.`ItemLevel` <= v.`ItemLevel`
         ORDER BY s.`ItemLevel` DESC, s.`entry` LIMIT 1),
        -- an epic below the lowest stock epic rule: a blue one at or below it
        (SELECT s.`entry` FROM `item_template` s
         WHERE s.`Quality` = 3 AND v.`Quality` = 4 AND s.`class` IN (2, 4) AND s.`entry` < 900000
           AND s.`DisenchantID` > 0 AND s.`RequiredDisenchantSkill` > 0
           AND s.`ItemLevel` <= v.`ItemLevel`
         ORDER BY s.`ItemLevel` DESC, s.`entry` LIMIT 1),
        -- otherwise the nearest of the same quality above it
        (SELECT s.`entry` FROM `item_template` s
         WHERE s.`Quality` = v.`Quality` AND s.`class` IN (2, 4) AND s.`entry` < 900000
           AND s.`DisenchantID` > 0 AND s.`RequiredDisenchantSkill` > 0
         ORDER BY ABS(CAST(s.`ItemLevel` AS SIGNED) - CAST(v.`ItemLevel` AS SIGNED)), s.`entry` LIMIT 1))
    FROM `dm_cl_versions` v;

    UPDATE `dm_cl_versions` v
    JOIN `dm_cl_de_source` d ON d.`entry` = v.`entry`
    LEFT JOIN `item_template` s ON s.`entry` = d.`source`
    SET v.`DisenchantID`            = COALESCE(s.`DisenchantID`, 0),
        v.`RequiredDisenchantSkill` = COALESCE(s.`RequiredDisenchantSkill`, -1);

    INSERT INTO `item_template` SELECT * FROM `dm_cl_versions`;
END //
DELIMITER ;

CALL `dm_cl_make_quality`(2);
CALL `dm_cl_make_quality`(3);
CALL `dm_cl_make_quality`(4);

DROP PROCEDURE IF EXISTS `dm_cl_make_quality`;
DROP TEMPORARY TABLE IF EXISTS `dm_cl_versions`;
DROP TEMPORARY TABLE IF EXISTS `dm_cl_de_source`;
