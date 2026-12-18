#include "ofMain.h"
#include <algorithm>
#include <cmath>
#include <ctime>

struct Combatant {
    string name;
    int initRoll = 10;
    int dexMod = 0;
    int hp = 25;
    int maxHp = 25;
    bool isPlayer = true;
    bool poisoned = false;
    bool stunned = false;
    bool prone = false;
    bool concentrating = false;
};

class ofApp : public ofBaseApp {
public:
    int activeTab = 0; // 0 = Dice, 1 = Character/HP, 2 = Initiative
    float uiScale = 1.15f;

    // Color Palette (High-Contrast Dark Fantasy)
    ofColor bgCol{14, 16, 22};
    ofColor cardCol{24, 28, 38};
    ofColor headerCol{34, 40, 54};
    ofColor accentCol{218, 165, 32};   // Gold
    ofColor critCol{72, 219, 132};     // Emerald
    ofColor failCol{235, 77, 75};      // Crimson
    ofColor magicCol{130, 110, 245};   // Arcane Purple
    ofColor textCol{245, 247, 250};
    ofColor mutedCol{155, 165, 185};

    // Tab 1: Dice Roller State
    int diceSides[7] = {4, 6, 8, 10, 12, 20, 100};
    int diceCount = 1;
    int diceMod = 0;
    int advMode = 0; // 0 = Normal, 1 = Advantage, 2 = Disadvantage
    int lastTotal = 20;
    int lastRaw1 = 20;
    int lastRaw2 = 0;
    int lastDieType = 20;
    string lastBreakdown = "Tap any die below to roll!";
    vector<string> rollHistory;

    // Tab 2: Character Vitals & Spell Slots
    int curHp = 38;
    int maxHp = 38;
    int tempHp = 0;
    int deathSuccess = 0;
    int deathFail = 0;
    int slotMax[5] = {4, 3, 2, 0, 0};
    int slotCur[5] = {4, 3, 2, 0, 0};

    // Tab 3: Initiative & Combatants
    vector<Combatant> roster;
    int currentTurn = 0;
    int roundNum = 1;

    // Interactive Hitboxes
    ofRectangle tabBtns[3];
    ofRectangle dieBtns[7];
    ofRectangle countMinusBtn, countPlusBtn, modMinusBtn, modPlusBtn, advBtn, clearHistBtn;
    ofRectangle hpBtns[6]; // -5, -1, +1, +5, Temp+5, LongRest
    ofRectangle deathSuccBtns[3], deathFailBtns[3];
    ofRectangle slotBtns[5][4];
    ofRectangle initRollAllBtn, initNextTurnBtn, initAddMonsterBtn, initResetBtn;
    vector<ofRectangle> rowDmgBtns, rowHealBtns, rowCondBtns;

    void setup() override {
        ofSetFrameRate(60);
        ofSeedRandom(static_cast<unsigned int>(std::time(nullptr)));

        roster = {
            {"Fighter (PC)", 14, 2, 44, 44, true},
            {"Wizard (PC)", 16, 3, 26, 26, true},
            {"Cleric (PC)", 11, 1, 34, 34, true},
            {"Goblin Boss", 15, 2, 21, 21, false},
            {"Owlbear", 9, 1, 59, 59, false}
        };
        sortInitiative();
        layoutUI();
    }

    void layoutUI() {
        float w = ofGetWidth();
        float h = ofGetHeight();
        uiScale = ofClamp(std::min(w / 340.0f, h / 460.0f), 0.95f, 1.45f);
        float pad = 12.0f * uiScale;
        float gap = 8.0f * uiScale;
        float topBarH = 66.0f * uiScale;
        float tabBarH = 68.0f * uiScale;

        // Bottom Navigation Tabs
        float tabW = (w - 2.0f * pad - 2.0f * gap) / 3.0f;
        float tabY = h - tabBarH + 6.0f * uiScale;
        for (int i = 0; i < 3; ++i) {
            tabBtns[i].set(pad + i * (tabW + gap), tabY, tabW, tabBarH - 12.0f * uiScale);
        }

        float y0 = topBarH + pad;
        float availH = h - topBarH - tabBarH - 2.0f * pad;

        // --- TAB 1 LAYOUT (DICE) ---
        float resultH = 115.0f * uiScale;
        float ctrlH = 54.0f * uiScale;
        float ctrlY = y0 + resultH + gap;
        float halfW = (w - 2.0f * pad - gap) * 0.5f;

        countMinusBtn.set(pad, ctrlY, 48.0f * uiScale, ctrlH);
        countPlusBtn.set(pad + halfW - 48.0f * uiScale, ctrlY, 48.0f * uiScale, ctrlH);
        modMinusBtn.set(pad + halfW + gap, ctrlY, 48.0f * uiScale, ctrlH);
        modPlusBtn.set(w - pad - 48.0f * uiScale, ctrlY, 48.0f * uiScale, ctrlH);

        float advY = ctrlY + ctrlH + gap;
        advBtn.set(pad, advY, halfW, 50.0f * uiScale);
        clearHistBtn.set(pad + halfW + gap, advY, halfW, 50.0f * uiScale);

        float diceY = advY + 50.0f * uiScale + gap;
        float dieW4 = (w - 2.0f * pad - 3.0f * gap) / 4.0f;
        float dieH = 58.0f * uiScale;
        for (int i = 0; i < 4; ++i) {
            dieBtns[i].set(pad + i * (dieW4 + gap), diceY, dieW4, dieH);
        }
        float dieW3 = (w - 2.0f * pad - 2.0f * gap) / 3.0f;
        for (int i = 0; i < 3; ++i) {
            dieBtns[4 + i].set(pad + i * (dieW3 + gap), diceY + dieH + gap, dieW3, dieH);
        }

        // --- TAB 2 LAYOUT (HP & SPELLS) ---
        float hpBtnY = y0 + 96.0f * uiScale;
        float hpBtnW = (w - 2.0f * pad - 3.0f * gap) / 4.0f;
        for (int i = 0; i < 4; ++i) {
            hpBtns[i].set(pad + i * (hpBtnW + gap), hpBtnY, hpBtnW, 52.0f * uiScale);
        }
        hpBtns[4].set(pad, hpBtnY + 52.0f * uiScale + gap, halfW, 48.0f * uiScale);
        hpBtns[5].set(pad + halfW + gap, hpBtnY + 52.0f * uiScale + gap, halfW, 48.0f * uiScale);

        float dsY = hpBtnY + 114.0f * uiScale;
        for (int i = 0; i < 3; ++i) {
            deathSuccBtns[i].set(pad + 135.0f * uiScale + i * 42.0f * uiScale, dsY, 36.0f * uiScale, 36.0f * uiScale);
            deathFailBtns[i].set(pad + 135.0f * uiScale + i * 42.0f * uiScale, dsY + 44.0f * uiScale, 36.0f * uiScale, 36.0f * uiScale);
        }

        float spY = dsY + 96.0f * uiScale;
        for (int lvl = 0; lvl < 5; ++lvl) {
            for (int s = 0; s < 4; ++s) {
                slotBtns[lvl][s].set(pad + 110.0f * uiScale + s * 46.0f * uiScale, spY + lvl * 42.0f * uiScale, 38.0f * uiScale, 34.0f * uiScale);
            }
        }

        // --- TAB 3 LAYOUT (INITIATIVE) ---
        float initTopW = (w - 2.0f * pad - 3.0f * gap) / 4.0f;
        initRollAllBtn.set(pad, y0, initTopW, 50.0f * uiScale);
        initNextTurnBtn.set(pad + (initTopW + gap), y0, initTopW, 50.0f * uiScale);
        initAddMonsterBtn.set(pad + 2 * (initTopW + gap), y0, initTopW, 50.0f * uiScale);
        initResetBtn.set(pad + 3 * (initTopW + gap), y0, initTopW, 50.0f * uiScale);

        rowDmgBtns.resize(roster.size());
        rowHealBtns.resize(roster.size());
        rowCondBtns.resize(roster.size());
        float listY = y0 + 58.0f * uiScale;
        float rowH = 62.0f * uiScale;
        for (size_t i = 0; i < roster.size(); ++i) {
            float ry = listY + i * (rowH + 6.0f * uiScale);
            rowDmgBtns[i].set(w - pad - 156.0f * uiScale, ry + 8.0f * uiScale, 46.0f * uiScale, 46.0f * uiScale);
            rowHealBtns[i].set(w - pad - 104.0f * uiScale, ry + 8.0f * uiScale, 46.0f * uiScale, 46.0f * uiScale);
            rowCondBtns[i].set(w - pad - 52.0f * uiScale, ry + 8.0f * uiScale, 52.0f * uiScale, 46.0f * uiScale);
        }
    }
    void rollDice(int sides) {
        lastDieType = sides;
        int sum = 0;
        string rollsStr;

        if (sides == 20 && diceCount == 1 && advMode != 0) {
            int r1 = static_cast<int>(ofRandom(1, 21));
            int r2 = static_cast<int>(ofRandom(1, 21));
            lastRaw1 = r1;
            lastRaw2 = r2;
            int chosen = (advMode == 1) ? std::max(r1, r2) : std::min(r1, r2);
            sum = chosen;
            rollsStr = (advMode == 1 ? "ADV[" : "DIS[") + ofToString(r1) + "," + ofToString(r2) + "->" + ofToString(chosen) + "]";
        } else {
            lastRaw2 = 0;
            for (int i = 0; i < diceCount; ++i) {
                int r = static_cast<int>(ofRandom(1, sides + 1));
                if (i == 0) lastRaw1 = r;
                sum += r;
                if (i > 0) rollsStr += "+";
                rollsStr += ofToString(r);
            }
        }

        lastTotal = sum + diceMod;
        string modStr = (diceMod == 0) ? "" : (diceMod > 0 ? ("+" + ofToString(diceMod)) : ofToString(diceMod));
        lastBreakdown = ofToString(diceCount) + "d" + ofToString(sides) + modStr + " (" + rollsStr + ") = " + ofToString(lastTotal);

        rollHistory.insert(rollHistory.begin(), lastBreakdown);
        if (rollHistory.size() > 12) rollHistory.pop_back();
    }

    void sortInitiative() {
        std::sort(roster.begin(), roster.end(), [](const Combatant& a, const Combatant& b) {
            if (a.initRoll != b.initRoll) return a.initRoll > b.initRoll;
            return a.dexMod > b.dexMod;
        });
        currentTurn = 0;
    }

    void rollAllInitiative() {
        for (auto& c : roster) {
            c.initRoll = static_cast<int>(ofRandom(1, 21)) + c.dexMod;
        }
        roundNum = 1;
        sortInitiative();
    }

    void drawTxt(const string& s, float x, float y, float sc, ofColor col) {
        ofPushMatrix();
        ofTranslate(x, y);
        ofScale(sc, sc);
        ofSetColor(col);
        ofDrawBitmapString(s, 0, 0);
        ofPopMatrix();
    }

    void drawBtn(const ofRectangle& r, const string& label, ofColor fill, ofColor border, ofColor txtCol, float sc = 1.45f) {
        ofSetColor(fill);
        ofDrawRectRounded(r, 9.0f * uiScale);
        ofNoFill();
        ofSetLineWidth(2.0f * uiScale);
        ofSetColor(border);
        ofDrawRectRounded(r, 9.0f * uiScale);
        ofSetLineWidth(1.0f);
        ofFill();

        float s = sc * uiScale;
        float maxW = r.width - 10.0f * uiScale;
        float estW = label.size() * 8.0f * s;
        if (estW > maxW && estW > 0) s *= (maxW / estW);
        float tx = r.x + (r.width - label.size() * 8.0f * s) * 0.5f;
        float ty = r.y + r.height * 0.5f + 5.0f * uiScale;
        drawTxt(label, tx, ty, s, txtCol);
    }

    void drawDiceTab() {
        float w = ofGetWidth();
        float pad = 12.0f * uiScale;
        float y0 = 66.0f * uiScale + pad;
        float resultH = 115.0f * uiScale;

        // Result Display Card
        ofSetColor(cardCol);
        ofDrawRectRounded(pad, y0, w - 2.0f * pad, resultH, 10.0f * uiScale);

        ofColor numCol = textCol;
        string tag = "";
        if (lastDieType == 20 && diceCount == 1) {
            int eff = (advMode == 1) ? std::max(lastRaw1, lastRaw2) : (advMode == 2 ? std::min(lastRaw1, lastRaw2) : lastRaw1);
            if (eff == 20) { numCol = critCol; tag = "  NAT 20 CRIT!"; }
            else if (eff == 1) { numCol = failCol; tag = "  CRITICAL FAIL!"; }
        }

        drawTxt(ofToString(lastTotal) + tag, pad + 16.0f * uiScale, y0 + 54.0f * uiScale, 3.4f * uiScale, numCol);
        drawTxt(lastBreakdown, pad + 16.0f * uiScale, y0 + 94.0f * uiScale, 1.35f * uiScale, mutedCol);

        // Count & Modifier Controls
        ofSetColor(cardCol);
        ofDrawRectRounded(countMinusBtn.x, countMinusBtn.y, countPlusBtn.getRight() - countMinusBtn.x, countMinusBtn.height, 9.0f * uiScale);
        drawBtn(countMinusBtn, "-", headerCol, accentCol, textCol);
        drawBtn(countPlusBtn, "+", headerCol, accentCol, textCol);
        string cntLbl = ofToString(diceCount) + " Dice";
        drawTxt(cntLbl, countMinusBtn.getRight() + 14.0f * uiScale, countMinusBtn.y + 34.0f * uiScale, 1.45f * uiScale, textCol);

        ofSetColor(cardCol);
        ofDrawRectRounded(modMinusBtn.x, modMinusBtn.y, modPlusBtn.getRight() - modMinusBtn.x, modMinusBtn.height, 9.0f * uiScale);
        drawBtn(modMinusBtn, "-", headerCol, accentCol, textCol);
        drawBtn(modPlusBtn, "+", headerCol, accentCol, textCol);
        string modLbl = "Mod " + string(diceMod >= 0 ? "+" : "") + ofToString(diceMod);
        drawTxt(modLbl, modMinusBtn.getRight() + 12.0f * uiScale, modMinusBtn.y + 34.0f * uiScale, 1.45f * uiScale, textCol);

        // Advantage & Clear History
        string advLabel = (advMode == 0) ? "d20: Normal" : (advMode == 1 ? "d20: ADVANTAGE" : "d20: DISADVANTAGE");
        ofColor advBorder = (advMode == 1) ? critCol : (advMode == 2 ? failCol : mutedCol);
        drawBtn(advBtn, advLabel, cardCol, advBorder, textCol, 1.35f);
        drawBtn(clearHistBtn, "Clear Log", cardCol, mutedCol, mutedCol, 1.35f);

        // Polyhedral Dice Buttons
        for (int i = 0; i < 7; ++i) {
            bool isD20 = (diceSides[i] == 20);
            drawBtn(dieBtns[i], "d" + ofToString(diceSides[i]),
                    isD20 ? accentCol : headerCol,
                    isD20 ? accentCol : mutedCol,
                    isD20 ? bgCol : textCol, 1.7f);
        }

        // Roll History Log
        float histY = dieBtns[6].getBottom() + 14.0f * uiScale;
        drawTxt("RECENT ROLLS", pad, histY + 14.0f * uiScale, 1.25f * uiScale, accentCol);
        for (size_t i = 0; i < rollHistory.size(); ++i) {
            float ry = histY + 38.0f * uiScale + i * 24.0f * uiScale;
            if (ry > tabBtns[0].y - 10.0f * uiScale) break;
            drawTxt(rollHistory[i], pad + 6.0f * uiScale, ry, 1.3f * uiScale, i == 0 ? textCol : mutedCol);
        }
    }
    void drawCharacterTab() {
        float w = ofGetWidth();
        float pad = 12.0f * uiScale;
        float y0 = 66.0f * uiScale + pad;

        // HP Bar Card
        ofSetColor(cardCol);
        ofDrawRectRounded(pad, y0, w - 2.0f * pad, 86.0f * uiScale, 10.0f * uiScale);
        float pct = ofClamp(static_cast<float>(curHp) / std::max(1, maxHp), 0.0f, 1.0f);
        ofColor hpCol = (pct > 0.5f) ? critCol : (pct > 0.25f ? accentCol : failCol);

        ofSetColor(bgCol);
        ofDrawRectRounded(pad + 12.0f * uiScale, y0 + 48.0f * uiScale, w - 2.0f * pad - 24.0f * uiScale, 24.0f * uiScale, 6.0f * uiScale);
        ofSetColor(hpCol);
        ofDrawRectRounded(pad + 12.0f * uiScale, y0 + 48.0f * uiScale, (w - 2.0f * pad - 24.0f * uiScale) * pct, 24.0f * uiScale, 6.0f * uiScale);

        string hpText = "HP: " + ofToString(curHp) + " / " + ofToString(maxHp) + (tempHp > 0 ? (" (+" + ofToString(tempHp) + " Temp)") : "");
        drawTxt(hpText, pad + 14.0f * uiScale, y0 + 34.0f * uiScale, 1.75f * uiScale, textCol);

        drawBtn(hpBtns[0], "-5", headerCol, failCol, failCol);
        drawBtn(hpBtns[1], "-1", headerCol, failCol, textCol);
        drawBtn(hpBtns[2], "+1", headerCol, critCol, textCol);
        drawBtn(hpBtns[3], "+5", headerCol, critCol, critCol);
        drawBtn(hpBtns[4], "+5 Temp HP", cardCol, magicCol, textCol, 1.35f);
        drawBtn(hpBtns[5], "Long Rest", cardCol, accentCol, accentCol, 1.35f);

        // Death Saves
        float dsY = deathSuccBtns[0].y;
        drawTxt("Death Saves", pad, dsY + 24.0f * uiScale, 1.45f * uiScale, critCol);
        drawTxt("Death Fails", pad, dsY + 68.0f * uiScale, 1.45f * uiScale, failCol);
        for (int i = 0; i < 3; ++i) {
            drawBtn(deathSuccBtns[i], i < deathSuccess ? "OK" : "", i < deathSuccess ? critCol : cardCol, critCol, bgCol, 1.2f);
            drawBtn(deathFailBtns[i], i < deathFail ? "X" : "", i < deathFail ? failCol : cardCol, failCol, textCol, 1.2f);
        }

        // Spell Slots
        float spY = slotBtns[0][0].y;
        for (int lvl = 0; lvl < 5; ++lvl) {
            drawTxt("Lvl " + ofToString(lvl + 1) + " Slots", pad, spY + lvl * 42.0f * uiScale + 23.0f * uiScale, 1.4f * uiScale, magicCol);
            for (int s = 0; s < 4; ++s) {
                bool avail = (s < slotCur[lvl]);
                drawBtn(slotBtns[lvl][s], avail ? "*" : "-", avail ? magicCol : cardCol, magicCol, textCol, 1.4f);
            }
        }
    }

    void drawInitiativeTab() {
        float w = ofGetWidth();
        float pad = 12.0f * uiScale;
        drawBtn(initRollAllBtn, "Roll Init", headerCol, accentCol, accentCol, 1.3f);
        drawBtn(initNextTurnBtn, "Next Turn", accentCol, accentCol, bgCol, 1.3f);
        drawBtn(initAddMonsterBtn, "+ Foe", headerCol, critCol, textCol, 1.3f);
        drawBtn(initResetBtn, "Reset", headerCol, failCol, textCol, 1.3f);

        float listY = initRollAllBtn.getBottom() + 8.0f * uiScale;
        float rowH = 62.0f * uiScale;
        for (size_t i = 0; i < roster.size(); ++i) {
            float ry = listY + i * (rowH + 6.0f * uiScale);
            if (ry + rowH > tabBtns[0].y - 6.0f * uiScale) break;
            bool isTurn = (static_cast<int>(i) == currentTurn);
            ofSetColor(isTurn ? headerCol : cardCol);
            ofDrawRectRounded(pad, ry, w - 2.0f * pad, rowH, 8.0f * uiScale);
            if (isTurn) {
                ofNoFill();
                ofSetLineWidth(2.5f * uiScale);
                ofSetColor(accentCol);
                ofDrawRectRounded(pad, ry, w - 2.0f * pad, rowH, 8.0f * uiScale);
                ofSetLineWidth(1.0f);
                ofFill();
            }

            const Combatant& c = roster[i];
            string conds = string(c.poisoned ? " [PSN]" : "") + (c.stunned ? " [STN]" : "") + (c.prone ? " [PRN]" : "");
            drawTxt(ofToString(c.initRoll) + " | " + c.name + conds, pad + 10.0f * uiScale, ry + 26.0f * uiScale, 1.4f * uiScale, c.isPlayer ? textCol : failCol);
            drawTxt("HP: " + ofToString(c.hp) + "/" + ofToString(c.maxHp), pad + 10.0f * uiScale, ry + 50.0f * uiScale, 1.25f * uiScale, mutedCol);

            drawBtn(rowDmgBtns[i], "-3", bgCol, failCol, failCol, 1.3f);
            drawBtn(rowHealBtns[i], "+3", bgCol, critCol, critCol, 1.3f);
            drawBtn(rowCondBtns[i], "Cond", bgCol, magicCol, textCol, 1.15f);
        }
    }

    void draw() override {
        ofBackground(bgCol);
        float w = ofGetWidth();
        ofSetColor(headerCol);
        ofDrawRectangle(0, 0, w, 66.0f * uiScale);
        drawTxt("D&D 5e Companion", 14.0f * uiScale, 42.0f * uiScale, 2.0f * uiScale, accentCol);
        string sub = "Round " + ofToString(roundNum);
        drawTxt(sub, w - 125.0f * uiScale, 42.0f * uiScale, 1.5f * uiScale, mutedCol);

        if (activeTab == 0) drawDiceTab();
        else if (activeTab == 1) drawCharacterTab();
        else drawInitiativeTab();

        ofSetColor(headerCol);
        ofDrawRectangle(0, ofGetHeight() - 68.0f * uiScale, w, 68.0f * uiScale);
        const string names[3] = {"Dice", "HP / Spells", "Combat"};
        for (int i = 0; i < 3; ++i) {
            bool sel = (activeTab == i);
            drawBtn(tabBtns[i], names[i], sel ? accentCol : cardCol, sel ? accentCol : mutedCol, sel ? bgCol : textCol, 1.45f);
        }
    }

    void mousePressed(int x, int y, int button) override {
        for (int i = 0; i < 3; ++i) {
            if (tabBtns[i].inside(x, y)) { activeTab = i; layoutUI(); return; }
        }

        if (activeTab == 0) {
            if (countMinusBtn.inside(x, y)) { diceCount = std::max(1, diceCount - 1); return; }
            if (countPlusBtn.inside(x, y)) { diceCount = std::min(12, diceCount + 1); return; }
            if (modMinusBtn.inside(x, y)) { diceMod = std::max(-15, diceMod - 1); return; }
            if (modPlusBtn.inside(x, y)) { diceMod = std::min(25, diceMod + 1); return; }
            if (advBtn.inside(x, y)) { advMode = (advMode + 1) % 3; return; }
            if (clearHistBtn.inside(x, y)) { rollHistory.clear(); return; }
            for (int i = 0; i < 7; ++i) {
                if (dieBtns[i].inside(x, y)) { rollDice(diceSides[i]); return; }
            }
        } else if (activeTab == 1) {
            auto applyDamage = [&](int dmg) {
                if (tempHp > 0) {
                    int absorbed = std::min(tempHp, dmg);
                    tempHp -= absorbed;
                    dmg -= absorbed;
                }
                curHp = std::max(0, curHp - dmg);
            };
            if (hpBtns[0].inside(x, y)) applyDamage(5);
            else if (hpBtns[1].inside(x, y)) applyDamage(1);
            else if (hpBtns[2].inside(x, y)) curHp = std::min(maxHp, curHp + 1);
            else if (hpBtns[3].inside(x, y)) curHp = std::min(maxHp, curHp + 5);
            else if (hpBtns[4].inside(x, y)) tempHp += 5;
            else if (hpBtns[5].inside(x, y)) {
                curHp = maxHp; tempHp = 0; deathSuccess = 0; deathFail = 0;
                for (int l = 0; l < 5; ++l) slotCur[l] = slotMax[l];
            }
            for (int i = 0; i < 3; ++i) {
                if (deathSuccBtns[i].inside(x, y)) deathSuccess = (deathSuccess == i + 1) ? i : i + 1;
                if (deathFailBtns[i].inside(x, y)) deathFail = (deathFail == i + 1) ? i : i + 1;
            }
            for (int l = 0; l < 5; ++l) {
                for (int s = 0; s < 4; ++s) {
                    if (slotBtns[l][s].inside(x, y)) {
                        if (s < slotCur[l]) slotCur[l] = s;
                        else { slotCur[l] = s + 1; slotMax[l] = std::max(slotMax[l], s + 1); }
                    }
                }
            }
        } else if (activeTab == 2) {
            if (initRollAllBtn.inside(x, y)) { rollAllInitiative(); return; }
            if (initNextTurnBtn.inside(x, y) && !roster.empty()) {
                currentTurn = (currentTurn + 1) % static_cast<int>(roster.size());
                if (currentTurn == 0) roundNum++;
                return;
            }
            if (initAddMonsterBtn.inside(x, y) && roster.size() < 8) {
                int r = static_cast<int>(ofRandom(1, 21)) + 1;
                roster.push_back({"Bandit #" + ofToString(roster.size() + 1), r, 1, 16, 16, false});
                sortInitiative();
                layoutUI();
                return;
            }
            if (initResetBtn.inside(x, y)) {
                for (auto& c : roster) { c.hp = c.maxHp; c.poisoned = c.stunned = c.prone = false; }
                roundNum = 1; currentTurn = 0;
                return;
            }
            for (size_t i = 0; i < roster.size(); ++i) {
                if (rowDmgBtns[i].inside(x, y)) { roster[i].hp = std::max(0, roster[i].hp - 3); return; }
                if (rowHealBtns[i].inside(x, y)) { roster[i].hp = std::min(roster[i].maxHp, roster[i].hp + 3); return; }
                if (rowCondBtns[i].inside(x, y)) {
                    if (!roster[i].poisoned && !roster[i].stunned && !roster[i].prone) roster[i].poisoned = true;
                    else if (roster[i].poisoned) { roster[i].poisoned = false; roster[i].stunned = true; }
                    else if (roster[i].stunned) { roster[i].stunned = false; roster[i].prone = true; }
                    else roster[i].prone = false;
                    return;
                }
            }
        }
    }

    void windowResized(int w, int h) override { layoutUI(); }
};

int main() {
    ofSetupOpenGL(1280, 800, OF_WINDOW);
    ofRunApp(new ofApp());
    return 0;
}
