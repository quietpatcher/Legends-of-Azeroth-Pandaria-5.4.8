-- This file is part of the guild recruiters, a module for the Legends of Azeroth Pandaria Project.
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

-- Characters database. Removes the tables of guild_recruiter_characters.sql with everything in them. Members who joined through
-- a recruiter stay in their guild. Run it with the world server off.
DROP TABLE IF EXISTS `guild_recruiter_join`;
DROP TABLE IF EXISTS `guild_recruiter_guild`;
DROP TABLE IF EXISTS `guild_recruiter_kind`;
