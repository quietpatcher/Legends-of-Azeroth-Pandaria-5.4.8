-- This file is part of BotLife, a module for the Legends of Azeroth Pandaria Project.
--
-- This program is free software; you can redistribute it and/or modify it
-- under the terms of the GNU General Public License as published by the
-- Free Software Foundation; either version 2 of the License, or (at your
-- option) any later version.
--
-- This program is distributed in the hope that it will be useful, but WITHOUT
-- ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
-- FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
-- more details.
--
-- You should have received a copy of the GNU General Public License along
-- with this program. If not, see <http://www.gnu.org/licenses/>.

-- Auth database.
-- Permissions of the in-game report commands.
-- 197 = Gamemaster Commands, 199 = Player Commands. Rerunnable.
INSERT INTO `rbac_permissions` (`id`, `name`) VALUES (1900, 'Command: issue'), (1901, 'Command: bugreport')
    ON DUPLICATE KEY UPDATE `name` = VALUES(`name`);
INSERT IGNORE INTO `rbac_linked_permissions` (`id`, `linkedId`) VALUES (197, 1900), (199, 1901);
