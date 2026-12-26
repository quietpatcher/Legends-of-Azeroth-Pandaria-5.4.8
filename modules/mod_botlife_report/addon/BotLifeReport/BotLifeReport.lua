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

-- BotLifeReport: report a bug on your realm without leaving the game.
-- One small button. Pick a category, say in a line what is wrong, send. Your reports and the
-- questions about them show in the same window, and you can answer a question there.
-- The addon talks to the server through the chat commands .bugreport, .bugmine and .bugreply;
-- the server answers with lines that start with "BLR^", which are hidden from the chat.

local ADDON = "BotLifeReport"
local PREFIX = "|cff33ff99BotLifeReport|r: "
local WIDTH = 330
local PAD = 10
local MAX_TEXT = 180       -- one chat line; a longer text goes in parts when the server knows .bugmore
local PART = 200           -- characters per part of a long text
local longMax              -- the maximum of the server for a text in parts, nil = the server does not know .bugmore
local probedAt             -- GetTime() of the question ".bugmore" after logging in
local MINE_ROWS = 5
local CATEGORIES = { "Quest", "NPC", "Item", "Dungeon", "Other" }

local category = 1
local questID, questName = 0, nil
local mine = {}            -- my open points, as received from .bugmine
local incoming             -- the list that is coming in
local replyTo              -- the point the answer box belongs to
local askAfter             -- seconds until the next .bugmine
local announced = {}       -- questions already mentioned in chat this session

local function SetVisible(f, show) if show then f:Show() else f:Hide() end end

-- as a whisper to yourself: the server reads a command in any chat type, a whisper also works while you are dead,
-- and nothing shows in public chat
local function Send(cmd)
    SendChatMessage(cmd, "WHISPER", nil, (UnitName("player")))
end

-- a text longer than one chat line: the first parts as ".bugmore <part>", the last part with the command itself.
-- Parts are cut at a space; the server joins them with a space.
local function SendLong(command, text)
    local parts = {}
    while #text > PART do
        local cut = PART
        for i = PART, math.floor(PART / 2), -1 do
            if text:sub(i, i) == " " then cut = i break end
        end
        parts[#parts + 1] = strtrim(text:sub(1, cut))
        text = strtrim(text:sub(cut + 1))
    end
    for _, part in ipairs(parts) do Send(".bugmore " .. part) end
    Send(command .. text)
end

-- text for one chat command: no separator of the protocol, no client escape codes
local function Plain(text)
    return (strtrim(text or ""):gsub("[%^|]", " "))
end

------------------------------------------------------------------------------------------
-- the window
------------------------------------------------------------------------------------------

local frame = CreateFrame("Frame", "BotLifeReportFrame", UIParent)
frame:SetSize(WIDTH, 100)
frame:SetPoint("CENTER", 0, 80)
frame:SetFrameStrata("DIALOG")
frame:SetBackdrop({
    bgFile = "Interface\\DialogFrame\\UI-DialogBox-Background",
    edgeFile = "Interface\\Tooltips\\UI-Tooltip-Border",
    tile = true, tileSize = 16, edgeSize = 16,
    insets = { left = 4, right = 4, top = 4, bottom = 4 },
})
frame:SetBackdropColor(0, 0, 0, 0.9)
frame:EnableMouse(true)
frame:SetMovable(true)
frame:SetClampedToScreen(true)
frame:RegisterForDrag("LeftButton")
frame:SetScript("OnDragStart", frame.StartMoving)
frame:SetScript("OnDragStop", frame.StopMovingOrSizing)
frame:Hide()
tinsert(UISpecialFrames, "BotLifeReportFrame")     -- Esc closes it

local title = frame:CreateFontString(nil, "OVERLAY", "GameFontNormal")
title:SetPoint("TOPLEFT", PAD, -PAD)
title:SetText("Report a bug")

local close = CreateFrame("Button", nil, frame, "UIPanelCloseButton")
close:SetPoint("TOPRIGHT", 2, 2)

local function Label(text, y)
    local fs = frame:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    fs:SetPoint("TOPLEFT", PAD, -y)
    fs:SetWidth(WIDTH - 2 * PAD)
    fs:SetJustifyH("LEFT")
    fs:SetText(text)
    return fs
end

local function Button(text, width, x, y, onClick)
    local b = CreateFrame("Button", nil, frame, "UIPanelButtonTemplate")
    b:SetNormalFontObject("GameFontNormalSmall")
    b:SetHighlightFontObject("GameFontHighlightSmall")
    b:SetSize(width, 22)
    b:SetPoint("TOPLEFT", x, -y)
    b:SetText(text)
    b:SetScript("OnClick", onClick)
    return b
end

local boxCount = 0
local function Box(y, hint)
    boxCount = boxCount + 1
    local box = CreateFrame("EditBox", "BotLifeReportBox" .. boxCount, frame, "InputBoxTemplate")
    box:SetFontObject("GameFontHighlightSmall")
    box:SetSize(WIDTH - 2 * PAD - 8, 20)
    box:SetPoint("TOPLEFT", PAD + 6, -y)
    box:SetAutoFocus(false)
    box:SetMaxLetters(MAX_TEXT)
    box.hint = box:CreateFontString(nil, "ARTWORK", "GameFontDisableSmall")
    box.hint:SetPoint("LEFT", 1, 0)
    box.hint:SetText(hint)
    local function UpdateHint(self) SetVisible(self.hint, self:GetText() == "" and not self:HasFocus()) end
    box:SetScript("OnEscapePressed", box.ClearFocus)
    box:SetScript("OnEditFocusGained", UpdateHint)
    box:SetScript("OnEditFocusLost", UpdateHint)
    box:SetScript("OnTextChanged", UpdateHint)
    return box
end

-- 1. category
Label("What is it about?", 34)
local categoryButtons = {}
local questButton

local function ShowCategory()
    for i, b in ipairs(categoryButtons) do
        if i == category then b:LockHighlight() else b:UnlockHighlight() end
    end
    SetVisible(questButton, CATEGORIES[category] == "Quest")
end

for i, name in ipairs(CATEGORIES) do
    categoryButtons[i] = Button(name, 60, PAD + (i - 1) * 62, 48, function()
        category = i
        ShowCategory()
    end)
end

-- 2. which quest (only for the category Quest): click to step through your quest log
local function QuestLog()
    local quests = {}
    for i = 1, (GetNumQuestLogEntries()) do
        local name, _, _, _, isHeader, _, _, _, id = GetQuestLogTitle(i)
        if name and not isHeader and tonumber(id) and tonumber(id) > 0 then
            quests[#quests + 1] = { id = tonumber(id), name = name }
        end
    end
    return quests
end

local function ShowQuest()
    questButton:SetText(questName and ("Quest: " .. questName) or "Quest: click to pick one from your quest log")
end

questButton = Button("", WIDTH - 2 * PAD, PAD, 74, function(_, mouse)
    local quests = QuestLog()
    local at = 0
    for i, q in ipairs(quests) do
        if q.id == questID then at = i end
    end
    local q = mouse ~= "RightButton" and quests[at + 1] or nil    -- after the last one, or right click: none
    questID, questName = q and q.id or 0, q and q.name or nil
    ShowQuest()
end)
questButton:RegisterForClicks("LeftButtonUp", "RightButtonUp")

-- 3. what is wrong
local textBox = Box(101, "What is wrong?")

-- 4. the place
local place = CreateFrame("CheckButton", "BotLifeReportPlace", frame, "UICheckButtonTemplate")
place:SetSize(22, 22)
place:SetPoint("TOPLEFT", PAD - 2, -124)
place:SetChecked(false)      -- the location is only sent when the player ticks the box
local placeText = frame:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
placeText:SetPoint("LEFT", place, "RIGHT", 2, 0)
placeText:SetText("I am at the spot where it happens (send my location)")

local function SendReport()
    local text = Plain(textBox:GetText())
    if text == "" then
        print(PREFIX .. "type in a line what is wrong first.")
        return
    end
    local isQuest = CATEGORIES[category] == "Quest"
    SendLong(format(".bugreport %d^%s^%d^", place:GetChecked() and 1 or 0, CATEGORIES[category], isQuest and questID or 0), text)
    place:SetChecked(false)      -- asked again for every report
    textBox:SetText("")
    textBox:ClearFocus()
end

local sendButton = Button("Send", 80, WIDTH - PAD - 80, 124, SendReport)
textBox:SetScript("OnEnterPressed", SendReport)

-- 5. my reports, and the question that is waiting for me
local mineTitle = Label("", 156)
local mineRows = {}
for i = 1, MINE_ROWS do
    local row = CreateFrame("Button", nil, frame)
    row:SetSize(WIDTH - 2 * PAD, 14)
    row:SetPoint("TOPLEFT", PAD, -(156 + i * 15))
    row.text = row:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    row.text:SetAllPoints()
    row.text:SetJustifyH("LEFT")
    row.text:SetWordWrap(false)
    row:SetHighlightTexture("Interface\\QuestFrame\\UI-QuestTitleHighlight", "ADD")
    row:SetScript("OnEnter", function(self)
        if not self.item then return end
        GameTooltip:SetOwner(self, "ANCHOR_TOP")
        GameTooltip:SetText(format("#%d  %d%% done", self.item.id, self.item.pct), 1, 1, 1)
        GameTooltip:AddLine(self.item.title, 1, 0.82, 0, true)
        if self.item.question ~= "" then GameTooltip:AddLine("Question: " .. self.item.question, 1, 0.5, 0.2, true) end
        GameTooltip:Show()
    end)
    row:SetScript("OnLeave", GameTooltip_Hide)
    mineRows[i] = row
end

local questionText = frame:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
questionText:SetWidth(WIDTH - 2 * PAD)
questionText:SetJustifyH("LEFT")
local answerBox = Box(0, "Your answer")
local answerButton

local function OpenQuestion()
    for _, item in ipairs(mine) do
        if item.question ~= "" then return item end
    end
end

local function Layout()
    local shown = math.min(#mine, MINE_ROWS)
    mineTitle:SetText(shown == 0 and "|cff888888You have no open reports.|r" or "Your open reports")
    for i, row in ipairs(mineRows) do
        local item = mine[i]
        row.item = item
        SetVisible(row, item ~= nil)
        if item then
            row.text:SetText(format("%s#%d|r  %d%%  %s", item.question ~= "" and "|cffff8040" or "|cffffd100", item.id, item.pct, item.title))
        end
    end

    local y = 156 + (shown + 1) * 15 + 4
    local item = OpenQuestion()
    replyTo = item and item.id or nil
    SetVisible(questionText, item ~= nil)
    SetVisible(answerBox, item ~= nil)
    SetVisible(answerButton, item ~= nil)
    if item then
        questionText:ClearAllPoints()
        questionText:SetPoint("TOPLEFT", PAD, -y)
        questionText:SetText(format("|cffff8040Question about #%d:|r %s", item.id, item.question))
        y = y + questionText:GetStringHeight() + 6
        answerBox:ClearAllPoints()
        answerBox:SetPoint("TOPLEFT", PAD + 6, -y)
        answerBox:SetWidth(WIDTH - 2 * PAD - 8 - 74)
        answerButton:ClearAllPoints()
        answerButton:SetPoint("TOPLEFT", WIDTH - PAD - 70, -(y - 1))
        y = y + 26
    end
    frame:SetHeight(y + PAD)
end

local function SendAnswer()
    local text = Plain(answerBox:GetText())
    if not replyTo then return end
    if text == "" then
        print(PREFIX .. "type your answer first.")
        return
    end
    SendLong(".bugreply " .. replyTo .. "^", text)
    answerBox:SetText("")
    answerBox:ClearFocus()
end

answerButton = Button("Answer", 70, 0, 0, SendAnswer)
answerBox:SetScript("OnEnterPressed", SendAnswer)

-- drag the corner at the bottom right to make the window bigger or smaller; /bug scale 1.5 does the same
local grip = CreateFrame("Button", nil, frame)
grip:SetSize(16, 16)
grip:SetPoint("BOTTOMRIGHT", -3, 3)
grip:SetNormalTexture("Interface\\ChatFrame\\UI-ChatIM-SizeGrabber-Up")
grip:SetHighlightTexture("Interface\\ChatFrame\\UI-ChatIM-SizeGrabber-Highlight")
grip:SetPushedTexture("Interface\\ChatFrame\\UI-ChatIM-SizeGrabber-Down")
local function SetScale(scale)
    scale = math.max(0.7, math.min(2.5, tonumber(scale) or 1))
    frame:SetScale(scale)
    BotLifeReportDB.scale = scale
end
grip:SetScript("OnMouseDown", function(self)
    self.startX, self.startScale = GetCursorPosition(), frame:GetScale()
    self:SetScript("OnUpdate", function()
        local x = GetCursorPosition()
        SetScale(self.startScale + (x - self.startX) / (UIParent:GetEffectiveScale() * WIDTH))
    end)
end)
grip:SetScript("OnMouseUp", function(self) self:SetScript("OnUpdate", nil) end)
grip:SetScript("OnEnter", function(self)
    GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
    GameTooltip:SetText("Drag to make the window bigger or smaller", 1, 1, 1)
    GameTooltip:Show()
end)
grip:SetScript("OnLeave", GameTooltip_Hide)

frame:SetScript("OnShow", function()
    ShowCategory()
    ShowQuest()
    Layout()
    Send(".bugmine")
end)

------------------------------------------------------------------------------------------
-- the button
------------------------------------------------------------------------------------------

local button = CreateFrame("Button", "BotLifeReportButton", UIParent, "UIPanelButtonTemplate")
button:SetSize(44, 22)
button:SetText("Bug")
button:SetMovable(true)
button:SetClampedToScreen(true)
button:RegisterForDrag("RightButton")
button:SetScript("OnDragStart", button.StartMoving)
button:SetScript("OnDragStop", function(self)
    self:StopMovingOrSizing()
    BotLifeReportDB.button = { self:GetLeft(), self:GetTop() }
end)
button:SetScript("OnClick", function() SetVisible(frame, not frame:IsShown()) end)
button:SetScript("OnEnter", function(self)
    GameTooltip:SetOwner(self, "ANCHOR_TOP")
    GameTooltip:SetText("Report a bug", 1, 1, 1)
    GameTooltip:AddLine("Click to open. Drag with the right mouse button to move.", 1, 0.82, 0, true)
    GameTooltip:AddLine("/bug hide takes the button away, /bug opens the window.", 0.6, 0.6, 0.6, true)
    GameTooltip:Show()
end)
button:SetScript("OnLeave", GameTooltip_Hide)

local function ShowButtonState()
    button:SetText(OpenQuestion() and "Bug |cffff8040?|r" or "Bug")
    SetVisible(button, not BotLifeReportDB.hideButton)
end

------------------------------------------------------------------------------------------
-- the server's answers
------------------------------------------------------------------------------------------

local function OnServerLine(msg)
    local _, kind, a, b, c, d, e = strsplit("^", msg, 7)
    if kind == "O" then
        -- the server knows .bugmore: long texts are possible
        longMax = tonumber(b)
        if longMax and longMax > MAX_TEXT then
            textBox:SetMaxLetters(longMax)
            answerBox:SetMaxLetters(longMax)
        end
    elseif kind == "A" then
        print(PREFIX .. "thanks, your report is sent. You can play on.")
        frame:Hide()
        askAfter = 75      -- by then the bug list may have taken it over
    elseif kind == "Y" then
        incoming = {}
    elseif kind == "M" and incoming then
        incoming[#incoming + 1] = { id = tonumber(a) or 0, pct = tonumber(b) or 0, title = d or "", question = c == "1" and (e or "") or "" }
    elseif kind == "Z" then
        mine, incoming = incoming or {}, nil
        for _, item in ipairs(mine) do
            if item.question ~= "" and not announced[item.id] then
                announced[item.id] = true
                print(format("%sthere is a question about your report #%d. Click the Bug button (or type /bug) to answer.", PREFIX, item.id))
            end
        end
        ShowButtonState()
        if frame:IsShown() then Layout() end
    elseif kind == "R" then
        print(PREFIX .. "thanks, your answer is sent.")
        for _, item in ipairs(mine) do
            if item.id == tonumber(a) then item.question = "" end
        end
        ShowButtonState()
        if frame:IsShown() then Layout() end
    elseif kind == "X" then
        if a == "wait" then
            print(PREFIX .. "not sent: wait " .. (b or "a few") .. " seconds and send it again.")
        elseif a == "long" then
            print(PREFIX .. "not sent: the text is too long.")
        elseif a == "limit" then
            print(PREFIX .. "not sent: you reached the number of reports for today.")
        else
            print(PREFIX .. "not sent: that report is closed already.")
        end
    end
end

ChatFrame_AddMessageEventFilter("CHAT_MSG_SYSTEM", function(_, _, msg)
    if type(msg) ~= "string" then return false end
    if msg:sub(1, 4) == "BLR^" then return true end
    -- a server without this module, or an older one, does not know .bugmore: hide its answer to the question after logging in
    return probedAt ~= nil and GetTime() - probedAt < 15 and msg:lower():find("no such command", 1, true) ~= nil
end)

SLASH_BOTLIFEREPORT1 = "/bug"
SLASH_BOTLIFEREPORT2 = "/botlifereport"
SlashCmdList.BOTLIFEREPORT = function(msg)
    msg = strtrim(msg or ""):lower()
    local scale = msg:match("^scale%s*([%d%.]*)$")
    if scale then
        SetScale(scale ~= "" and scale or 1)
        print(PREFIX .. format("window size %.1f (from 0.7 to 2.5; /bug scale resets it).", frame:GetScale()))
    elseif msg == "hide" or msg == "show" then
        BotLifeReportDB.hideButton = msg == "hide"
        ShowButtonState()
        print(PREFIX .. (BotLifeReportDB.hideButton and "button hidden. /bug opens the window, /bug show brings the button back." or "button shown."))
    else
        SetVisible(frame, not frame:IsShown())
    end
end

local events = CreateFrame("Frame")
events:RegisterEvent("ADDON_LOADED")
events:RegisterEvent("PLAYER_ENTERING_WORLD")
events:RegisterEvent("CHAT_MSG_SYSTEM")
events:SetScript("OnEvent", function(self, event, arg1)
    if event == "CHAT_MSG_SYSTEM" then
        if type(arg1) == "string" and arg1:sub(1, 4) == "BLR^" then OnServerLine(arg1) end
    elseif event == "ADDON_LOADED" then
        if arg1 ~= ADDON then return end
        BotLifeReportDB = BotLifeReportDB or {}
        button:ClearAllPoints()
        if BotLifeReportDB.button then
            button:SetPoint("TOPLEFT", UIParent, "BOTTOMLEFT", BotLifeReportDB.button[1], BotLifeReportDB.button[2])
        else
            button:SetPoint("TOPRIGHT", UIParent, "TOPRIGHT", -220, -4)
        end
        ShowButtonState()
        if BotLifeReportDB.scale then frame:SetScale(BotLifeReportDB.scale) end
        self:UnregisterEvent("ADDON_LOADED")
    elseif event == "PLAYER_ENTERING_WORLD" then
        -- once after logging in: is there a question about one of my reports?
        askAfter = askAfter or 12
        self:UnregisterEvent("PLAYER_ENTERING_WORLD")
    end
end)
events:SetScript("OnUpdate", function(_, elapsed)
    if not askAfter then return end
    askAfter = askAfter - elapsed
    if askAfter <= 0 then
        askAfter = nil
        Send(".bugmine")
        if not probedAt then
            probedAt = GetTime()
            Send(".bugmore")     -- does the server know long texts?
        end
    end
end)
