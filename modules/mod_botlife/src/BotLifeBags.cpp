/*
 * This file is part of BotLife, a module for the Legends of Azeroth Pandaria Project (LoA-Pandaria-Playerbots by
 * 1LineAtaTime). It builds on the playerbots module, which comes from AzerothCore mod-playerbots.
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * BotLife: the bags of a bot (loot containers, recipes, selling, cleaning up).
 */

#include "BotLife.h"
#include "BotLifeCompat.h"
#include "Bag.h"
#include "DBCStores.h"
#include "Item.h"
#include "LootMgr.h"
#include "ObjectMgr.h"
#include "Opcodes.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "QuestDef.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include <algorithm>
#include <set>
#include <tuple>
#include <unordered_map>
#include <vector>

uint32 BotLifeMgr::OpenLootContainers(Player* bot, uint32 max)
{
    if (!bot->IsAlive() || bot->GetLootGUID())
        return 0;
    std::vector<Item*> containers;
    auto consider = [&containers](Item* item)
    {
        if (!item)
            return;
        ItemTemplate const* proto = item->GetTemplate();
        if (proto && (proto->Flags & ITEM_FLAG_HAS_LOOT) && !proto->LockID && !item->HasFlag(ITEM_FIELD_DYNAMIC_FLAGS, ITEM_FLAG_WRAPPED))
            containers.push_back(item);
    };
    for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
        consider(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot));
    for (uint8 bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
        if (Bag* bag = bot->GetBagByPos(bagSlot))
            for (uint32 slot = 0; slot < bag->GetBagSize(); ++slot)
                consider(bag->GetItemByPos(uint8(slot)));

    uint32 opened = 0;
    for (Item* item : containers)
    {
        if (opened >= max)
            break;
        ObjectGuid const guid = item->GetGUID();
        WorldPacket data(CMSG_OPEN_ITEM, 2);
        data << uint8(item->GetBagSlot()) << uint8(item->GetSlot());
        bot->GetSession()->HandleOpenItemOpcode(data);
        if (bot->GetLootGUID() != guid)
            continue;   // not opened (a condition of the item, no loot)
        Loot* loot = &item->loot;
        uint32 const slots = uint32(loot->items.size() + loot->quest_items.size());
        for (uint32 slot = 0; slot < slots; ++slot)
            bot->StoreLootItem(uint8(slot), loot);
        if (loot->gold)
        {
            bot->ModifyMoney(int64(loot->gold), false);
            loot->gold = 0;
        }
        bot->GetSession()->DoLootRelease(guid);   // an emptied container is gone after this
        ++opened;
    }
    if (opened && _debug)
        BL_LOG_INFO("playerbots", "BotLife {}: opened {} loot containers from its bags", bot->GetName(), opened);
    return opened;
}

void BotLifeMgr::ManageBags(Player* bot, uint32 minFree, bool sellMaterials, BotLifeInfo const* t)
{
    // count free slots
    auto countFree = [bot]
    {
        uint32 n = 0;
        for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
            if (!bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
                ++n;
        for (uint8 bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
            if (Bag* bag = bot->GetBagByPos(bagSlot))
                n += bag->GetFreeSlots();
        return n;
    };
    uint32 freeSlots = countFree();
    // what a loot container holds needs a slot before the container itself goes
    if (freeSlots && bot->IsInWorld() && OpenLootContainers(bot, 6))   // not for a bot on its way to another map
    {
        EquipBagUpgrades(bot);   // what came out is put on at once
        freeSlots = countFree();
    }
    // A recipe the bot can learn is read, as a player does on the spot. A bot never did: the loot rules offer a recipe to a
    // character with the profession until it knows the spell, so it picked up the same pattern at every corpse.
    if (bot->IsInWorld() && bot->IsAlive() && !bot->IsInCombat())
    {
        std::vector<Item*> recipes;
        auto consider = [&recipes](Item* item)
        {
            if (!item)
                return;
            ItemTemplate const* proto = item->GetTemplate();
            if (proto && proto->Class == ITEM_CLASS_RECIPE && proto->Spells[1].SpellId > 0
                && proto->Spells[1].SpellTrigger == ITEM_SPELLTRIGGER_LEARN_SPELL_ID)
                recipes.push_back(item);
        };
        for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
            consider(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot));
        for (uint8 bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
            if (Bag* bag = bot->GetBagByPos(bagSlot))
                for (uint32 slot = 0; slot < bag->GetBagSize(); ++slot)
                    consider(bag->GetItemByPos(uint8(slot)));
        uint32 learned = 0;
        for (Item* item : recipes)
        {
            ItemTemplate const* proto = item->GetTemplate();
            uint32 const teaches = uint32(proto->Spells[1].SpellId);
            if (bot->HasSpell(teaches) || !sSpellMgr->GetSpellInfo(teaches) || bot->CanUseItem(item) != EQUIP_ERR_OK)
                continue;
            if (_debug)
                BL_LOG_INFO("playerbots", "BotLife {}: learned {} from {}", bot->GetName(), teaches, proto->Name1);
            bot->LearnSpell(teaches, false);
            uint32 count = 1;
            bot->DestroyItemCount(item, count, true);
            ++learned;
        }
        if (learned)
            freeSlots = countFree();
    }
    if (freeSlots >= minFree)
        return;

    // "sell" junk (and, when still full, plain white items that are not quest items or containers)
    uint64 money = 0;
    // pass 2 only - gathered materials (trade goods) go to the guild bank or the auction house on the next town
    // visit; they are vendored only when the bags are still full after junk and plain white items
    for (uint32 pass = 0; pass < (sellMaterials ? 3u : 2u) && freeSlots < minFree; ++pass)
    {
        uint32 maxQuality = pass == 0 ? ITEM_QUALITY_POOR : ITEM_QUALITY_NORMAL;
        auto consider = [&](uint8 bagSlot, uint8 slot, Item* item)
        {
            if (!item)
                return;
            ItemTemplate const* proto = item->GetTemplate();
            if (!proto || proto->Quality > maxQuality || proto->Class == ITEM_CLASS_QUEST || proto->Class == ITEM_CLASS_CONTAINER)
                return;
            if (pass >= 1 && (proto->Class == ITEM_CLASS_CONSUMABLE || !proto->SellPrice))
                return;
            if ((pass == 2) != (proto->Class == ITEM_CLASS_TRADE_GOODS) && pass > 0)
                return;
            money += uint64(proto->SellPrice) * item->GetCount();
            bot->DestroyItem(bagSlot, slot, true);
            ++freeSlots;
        };
        for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
            consider(INVENTORY_SLOT_BAG_0, slot, bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot));
        for (uint8 bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
            if (Bag* bag = bot->GetBagByPos(bagSlot))
                for (uint32 slot = 0; slot < bag->GetBagSize(); ++slot)
                    consider(bagSlot, uint8(slot), bag->GetItemByPos(uint8(slot)));
    }

    // still too full after the junk: sell what a player sells next. First wear what is better; the
    // gear that is left in the bags after that is not an upgrade. Then recipes, then food and drink beyond the four best stacks.
    if (freeSlots < minFree && !bot->IsInCombat())
    {
        EquipBagUpgrades(bot);
        freeSlots = countFree();
        std::set<uint32> needed;
        for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
            if (Quest const* quest = sObjectMgr->GetQuestTemplate(bot->GetQuestSlotQuestId(slot)))
                if (quest->GetSrcItemId())
                    needed.insert(quest->GetSrcItemId());
        struct BagSlot { uint8 bag; uint8 slot; Item* item; };
        auto collect = [bot]
        {
            std::vector<BagSlot> all;
            for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
                if (Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
                    all.push_back({ uint8(INVENTORY_SLOT_BAG_0), slot, item });
            for (uint8 bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
                if (Bag* bag = bot->GetBagByPos(bagSlot))
                    for (uint32 slot = 0; slot < bag->GetBagSize(); ++slot)
                        if (Item* item = bag->GetItemByPos(uint8(slot)))
                            all.push_back({ bagSlot, uint8(slot), item });
            return all;
        };
        auto keeps = [&](ItemTemplate const* proto)
        {
            return !proto || !proto->SellPrice || proto->StartQuest || proto->Class == ITEM_CLASS_QUEST || proto->Class == ITEM_CLASS_KEY
                || proto->Class == ITEM_CLASS_CONTAINER || (proto->Flags & ITEM_FLAG_HAS_LOOT) || proto->Quality > ITEM_QUALITY_RARE
                || needed.count(proto->ItemId) || bot->HasQuestForItem(proto->ItemId);
        };
        // On the way to town (sellMaterials is off) nothing that can be auctioned goes to the vendor. Elsewhere it goes last,
        // the common pieces before the rare ones, and only for the slots that are short.
        auto forAuction = [&](Item* item) { return !sellMaterials && IsForAuction(item); };
        auto sell = [&](BagSlot const& s)
        {
            money += uint64(s.item->GetTemplate()->SellPrice) * s.item->GetCount();
            bot->DestroyItem(s.bag, s.slot, true);
            ++freeSlots;
        };
        // gear that is not worn, then recipes
        for (uint32 what = 0; what < 2 && freeSlots < minFree; ++what)
        {
            std::vector<BagSlot> all = collect();
            std::stable_sort(all.begin(), all.end(), [this](BagSlot const& a, BagSlot const& b)
            {
                auto rank = [this](Item* item) { return IsForAuction(item) ? item->GetTemplate()->Quality : 0u; };
                return rank(a.item) < rank(b.item);
            });
            for (BagSlot const& s : all)
            {
                if (freeSlots >= minFree)
                    break;
                ItemTemplate const* proto = s.item->GetTemplate();
                if (keeps(proto) || forAuction(s.item))
                    continue;
                bool const gear = (proto->Class == ITEM_CLASS_ARMOR || proto->Class == ITEM_CLASS_WEAPON) && proto->Quality >= ITEM_QUALITY_UNCOMMON
                    && proto->InventoryType != INVTYPE_NON_EQUIP && proto->InventoryType != INVTYPE_BAG;
                if (what == 0 ? gear : proto->Class == ITEM_CLASS_RECIPE)
                    sell(s);
            }
        }
        // food and drink: the four best stacks stay
        if (freeSlots < minFree)
        {
            std::vector<BagSlot> food;
            for (BagSlot const& s : collect())
            {
                ItemTemplate const* proto = s.item->GetTemplate();
                if (!keeps(proto) && proto->Class == ITEM_CLASS_CONSUMABLE && proto->SubClass == ITEM_SUBCLASS_FOOD_DRINK)
                    food.push_back(s);
            }
            std::sort(food.begin(), food.end(), [](BagSlot const& a, BagSlot const& b)
            {
                return a.item->GetTemplate()->ItemLevel > b.item->GetTemplate()->ItemLevel;
            });
            for (size_t i = 4; i < food.size() && freeSlots < minFree; ++i)
                sell(food[i]);
        }
    }

    // the selling made room: open what is left of the loot containers
    if (freeSlots && freeSlots < minFree && OpenLootContainers(bot, 6))
    {
        EquipBagUpgrades(bot);
        freeSlots = countFree();
    }

    // still too full. Spare bags are never sold above, and a walker has no town visit to
    // empty its bags: with 40 of 40 slots taken every quest reward was refused ("turn-in refused").
    if (freeSlots < minFree)
    {
        bool walker = IsWalker(bot);
        std::set<uint32> provided;
        for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
            if (Quest const* quest = sObjectMgr->GetQuestTemplate(bot->GetQuestSlotQuestId(slot)))
                if (quest->GetSrcItemId())
                    provided.insert(quest->GetSrcItemId());
        auto lastResort = [&](uint8 bagSlot, uint8 slot, Item* item)
        {
            if (!item || freeSlots >= minFree)
                return;
            ItemTemplate const* proto = item->GetTemplate();
            // a loot container is there to be opened (it may hold better gear): it only goes when
            // the bags are completely full, so that nothing it holds would fit - one of them, the slot it frees opens the others
            bool const container = proto && (proto->Flags & ITEM_FLAG_HAS_LOOT) && !proto->LockID;
            bool const lootContainer = container && freeSlots == 0;
            if (container && !lootContainer)
                return;
            if (!proto || (proto->Class == ITEM_CLASS_QUEST && !lootContainer) || proto->Class == ITEM_CLASS_KEY || proto->StartQuest
                || proto->ItemId == 6948 || provided.count(proto->ItemId) || bot->HasQuestForItem(proto->ItemId))
                return;
            if (Bag* spare = item->ToBag())
            {
                if (!spare->IsEmpty())
                    return;
            }
            else if (!lootContainer && (!walker || proto->Quality > ITEM_QUALITY_UNCOMMON))
                return;
            money += uint64(proto->SellPrice) * item->GetCount();
            bot->DestroyItem(bagSlot, slot, true);
            ++freeSlots;
        };
        for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
            lastResort(INVENTORY_SLOT_BAG_0, slot, bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot));
        for (uint8 bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
            if (Bag* bag = bot->GetBagByPos(bagSlot))
                for (uint32 slot = 0; slot < bag->GetBagSize(); ++slot)
                    lastResort(bagSlot, uint8(slot), bag->GetItemByPos(uint8(slot)));
        // with the room that was made: open the loot containers that are left
        if (countFree() && OpenLootContainers(bot, 6))
            EquipBagUpgrades(bot);
    }
    // still too full after everything above. Quest-class items nobody in the log needs, and items
    // without a sell price, pile up for good: they are never sold, and a bot with 40 of 40 slots refuses every quest drop and reward.
    // Do what a player does: delete them, left-over quest items first; the rest only until minFree is reached.
    // The bot was short of room when this check started (see the early return above). Selling a few grey items often makes just
    // enough room again, and then this step was skipped every time: an active bot lived with two free slots and 45 stacks of an
    // old quest drop. So the step always runs here; what it removes while there is room is limited inside the loop.
    if (bot->IsInWorld() && !bot->IsInCombat())
    {
        // everything the quest log still needs: source item, item objectives (also complete ones, for the turn-in), item drops
        std::set<uint32> logNeeds;
        for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
            if (Quest const* quest = sObjectMgr->GetQuestTemplate(bot->GetQuestSlotQuestId(slot)))
            {
                if (quest->GetSrcItemId())
                    logNeeds.insert(quest->GetSrcItemId());
                for (QuestObjective const& obj : quest->GetObjectives())
                    if (obj.Type == QUEST_OBJECTIVE_ITEM && obj.ObjectID)
                        logNeeds.insert(obj.ObjectID);
                for (uint32 itemId : quest->ItemDrop)
                    if (itemId)
                        logNeeds.insert(itemId);
            }
        // items a vendor takes as (part of) the payment for something (honor/token vendors)
        static std::set<uint32> const vendorTokens = []
        {
            std::set<uint32> tokens;
            for (uint32 i = 0; i < sItemExtendedCostStore.GetNumRows(); ++i)
                if (ItemExtendedCostEntry const* cost = sItemExtendedCostStore.LookupEntry(i))
                    for (uint32 j = 0; j < MAX_ITEM_EXT_COST_ITEMS; ++j)
                        if (cost->RequiredItem[j])
                            tokens.insert(cost->RequiredItem[j]);
            return tokens;
        }();
        // a locked box the bot cannot open: no lock skill at all, or too little of it
        auto cannotOpen = [bot](ItemTemplate const* proto)
        {
            if (!(proto->Flags & ITEM_FLAG_HAS_LOOT) || !proto->LockID)
                return false;
            LockEntry const* lock = sLockStore.LookupEntry(proto->LockID);
            if (!lock)
                return false;
            for (uint32 i = 0; i < MAX_LOCK_CASE; ++i)
                if (lock->Type[i] == LOCK_KEY_SKILL && bot->GetSkillValue(SkillByLockType(LockType(lock->Index[i]))) >= lock->Skill[i])
                    return false;
            return true;
        };
        // a recipe the bot can never learn: it lacks the profession or its rank, lacks the required spell, or knows what it teaches
        auto deadRecipe = [bot](ItemTemplate const* proto)
        {
            if (proto->Class != ITEM_CLASS_RECIPE)
                return false;
            if (proto->RequiredSkill && (!bot->HasSkill(proto->RequiredSkill) || bot->GetSkillValue(proto->RequiredSkill) < proto->RequiredSkillRank))
                return true;
            if (proto->RequiredSpell && !bot->HasSpell(proto->RequiredSpell))
                return true;
            // the usual recipe: spell 483 on use, and the spell it teaches in the second spell slot
            if (proto->Spells[1].SpellId > 0 && proto->Spells[1].SpellTrigger == ITEM_SPELLTRIGGER_LEARN_SPELL_ID
                && bot->HasSpell(uint32(proto->Spells[1].SpellId)))
                return true;
            bool teaches = false;
            bool allKnown = true;
            for (auto const& spell : proto->Spells)
            {
                if (!spell.SpellId || spell.SpellTrigger != ITEM_SPELLTRIGGER_ON_USE)
                    continue;
                if (SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(uint32(spell.SpellId)))
                    for (uint8 e = 0; e < MAX_SPELL_EFFECTS; ++e)
                        if (spellInfo->Effects[e].Effect == SPELL_EFFECT_LEARN_SPELL && spellInfo->Effects[e].TriggerSpell)
                        {
                            teaches = true;
                            if (!bot->HasSpell(spellInfo->Effects[e].TriggerSpell))
                                allKnown = false;
                        }
            }
            return teaches && allKnown;
        };
        // an item that starts a quest the bot cannot take any more (rewarded, already in the log, closed to its race/class, or one BotLife never takes);
        // of several copies of a quest it can still take, one stays
        std::unordered_map<uint32, ObjectGuid> starterKept;
        auto deadStarter = [&](Item* item, ItemTemplate const* proto)
        {
            Quest const* quest = sObjectMgr->GetQuestTemplate(proto->StartQuest);
            if (!quest || quest->IsRepeatable() || quest->IsDailyOrWeekly())
                return false;
            bool dead = bot->GetQuestStatus(quest->GetQuestId()) != QUEST_STATUS_NONE
                || (bot->GetLevel() >= quest->GetMinLevel() && !bot->CanTakeQuest(quest, false))
                || StarterNever(bot, quest) || (t && t->skipQuests.count(quest->GetQuestId()));
            if (dead)
                return true;
            auto kept = starterKept.emplace(proto->ItemId, item->GetGUID()).first;
            return kept->second != item->GetGUID();
        };
        // what is never deleted
        auto protectedItem = [&](Item* item, ItemTemplate const* proto)
        {
            if (!proto || item->ToBag() || proto->ItemId == 6948 || logNeeds.count(proto->ItemId)
                || proto->Class == ITEM_CLASS_KEY || proto->Class == ITEM_CLASS_CONTAINER
                || proto->TotemCategory || vendorTokens.count(proto->ItemId) || bot->HasQuestForItem(proto->ItemId))
                return true;
            bool const recipe = deadRecipe(proto);
            // a recipe another character can use is sold at the auction house: an epic one never goes to the vendor, the others
            // only for the slots that are short, and none of them on the way to town
            if (recipe && IsForAuction(item) && (!sellMaterials || proto->Quality >= ITEM_QUALITY_EPIC || freeSlots >= minFree))
                return true;
            if ((proto->StartQuest && !deadStarter(item, proto)) || (proto->Quality > ITEM_QUALITY_UNCOMMON && !recipe))
                return true;
            if (proto->Class == ITEM_CLASS_MISCELLANEOUS && (proto->SubClass == ITEM_SUBCLASS_JUNK_MOUNT || proto->SubClass == ITEM_SUBCLASS_JUNK_PET))
                return true;
            if ((proto->Class == ITEM_CLASS_ARMOR || proto->Class == ITEM_CLASS_WEAPON)
                && (item->IsSoulBound() || proto->Bonding == BIND_ON_ACQUIRE || proto->Bonding == BIND_QUEST))
                return true;
            if (proto->Flags & ITEM_FLAG_HAS_LOOT)   // a loot container is opened elsewhere (only an unopenable lockbox is vendored below)
                return !cannotOpen(proto);
            // a usable item (potion, scroll, quest tool with an on-use spell) stays: a quest tool is not always listed as a quest objective
            // (a recipe that cannot be learned is on-use only because of the spell that teaches it)
            if (!recipe)
                for (auto const& spell : proto->Spells)
                    if (spell.SpellId && spell.SpellTrigger == ITEM_SPELLTRIGGER_ON_USE)
                        return true;
            return false;
        };
        uint32 dropped = 0;
        std::string names;
        // 0: left-over quest items, 1: lockboxes the bot cannot open (vendored), 2: other items without a sell price
        // (an unlearnable recipe and a quest item no quest in the log needs never become useful: once the cleanup runs, all of
        // them go, not only as many as the bags are short. A new drop lands in the first free slot and was the one deleted every
        // time, so a bot kept forty stacks of an old quest drop and lived with three free slots.)
        for (uint32 stage = 0; stage < 3; ++stage)
        {
            std::vector<std::tuple<uint8, uint8, Item*>> all;
            for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
                if (Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
                    all.emplace_back(uint8(INVENTORY_SLOT_BAG_0), slot, item);
            for (uint8 bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
                if (Bag* bag = bot->GetBagByPos(bagSlot))
                    for (uint32 slot = 0; slot < bag->GetBagSize(); ++slot)
                        if (Item* item = bag->GetItemByPos(uint8(slot)))
                            all.emplace_back(bagSlot, uint8(slot), item);
            for (auto const& [bagSlot, slot, item] : all)
            {
                ItemTemplate const* proto = item->GetTemplate();
                if (protectedItem(item, proto))
                    continue;
                if (freeSlots >= minFree && stage != 0 && !(stage == 2 && proto->Class == ITEM_CLASS_RECIPE))
                    continue;
                bool const lockbox = (proto->Flags & ITEM_FLAG_HAS_LOOT) != 0;   // not protected here means it cannot be opened
                bool const quest = proto->Class == ITEM_CLASS_QUEST;
                // an unlearnable recipe or a dead quest starter with a sell price is vendored with the lockboxes
                bool const vendorable = lockbox || proto->Class == ITEM_CLASS_RECIPE || proto->StartQuest;
                if (stage == 0 ? !quest : stage == 1 ? !(vendorable && proto->SellPrice) : (quest || lockbox || proto->SellPrice))
                    continue;
                if (dropped < 3)
                    names += (dropped ? ", " : "") + proto->Name1;
                if (stage == 1)
                    money += uint64(proto->SellPrice) * item->GetCount();
                bot->DestroyItem(bagSlot, slot, true);
                ++freeSlots;
                ++dropped;
            }
        }
        if (dropped)
            BL_LOG_INFO("playerbots", "BotLife {}: bags full, dropped {} items that nothing needs ({}{})", bot->GetName(), dropped, names,
                dropped > 3 ? ", ..." : "");
    }
    if (money)
    {
        Count(BLC_BAG_SELL);
        bot->ModifyMoney(int64(money));
    }
}
