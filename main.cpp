#include "ofMain.h"
#include <algorithm>
#include <cmath>

#ifdef TARGET_ANDROID
#include "ofxAndroid.h"
#include "ofWindowSettings.h"
#include <jni.h>
#endif
//easteregg
struct EditorTheme {
    string name;
    ofColor appBg, paneBg, headerBg, activeBorder, inactiveBorder;
    ofColor activeLineBg, lineNumColor, textColor, keywordColor, stringColor, commentColor;
};

struct EditorPane {
    string fileName = "notes.txt";
    int fileIndex = 0;
    string buffer;
    ofRectangle box;
    float scrollY = 0.0f, maxScrollY = 0.0f, lastTouchY = 0.0f;
    bool isDragging = false, didDragMove = false;
};

#ifdef TARGET_ANDROID
class ofApp : public ofxAndroidApp {
#else
class ofApp : public ofBaseApp {
#endif
public:
    EditorPane panes[2];
    int activePane = 0;
    bool settingsOpen = false;
    bool syntaxHighlighting = true;
    bool splitView = false;
    bool autoIndent = true;
    bool useTabs = false;
    bool wordWrap = true;
    bool lineNumbers = true;
    bool draggingSettings = false;
    bool settingsDidScroll = false;
    int themeIndex = 0;
    int focusedSetting = 0;
    int indentSpaces = 4;
    int fontScale = 150;
    vector<EditorTheme> themes;
    vector<string> fileList;
    string baseDir, statusMessage;
    float statusTimer = 0.0f;
    float uiScale = 1.0f;
    float settingsScrollY = 0.0f;
    float lastSettingsTouchY = 0.0f;
    ofRectangle newNoteButton;
    ofRectangle footerButtons[3];
    ofRectangle settingsDoneButton;
    ofRectangle settingsViewport;
    vector<ofRectangle> settingRows;
    vector<ofRectangle> settingMinusButtons;
    vector<ofRectangle> settingPlusButtons;

    void setup() override {
        ofSetFrameRate(60);
        themes = {
            {"OmniNote High Contrast", {8,10,14}, {18,22,29}, {31,38,49}, {0,220,255}, {174,187,203}, {43,54,69,255}, {214,224,237}, {255,255,255}, {255,231,0}, {110,255,168}, {194,204,217}},
            {"Dracula", {24,25,34}, {40,42,54}, {52,55,70}, {189,147,249}, {68,71,90}, {68,71,90,110}, {98,114,164}, {248,248,242}, {255,121,198}, {241,250,140}, {98,114,164}},
            {"Monokai", {28,29,24}, {39,40,34}, {54,56,48}, {166,226,46}, {73,72,62}, {73,72,62,120}, {144,144,138}, {248,248,242}, {249,38,114}, {230,219,116}, {117,113,94}},
            {"Solarized", {0,33,43}, {0,43,54}, {7,54,66}, {42,161,152}, {88,110,117}, {7,54,66,170}, {88,110,117}, {147,161,161}, {133,153,0}, {42,161,152}, {101,123,131}},
            {"Cyber Nord", {36,41,51}, {46,52,64}, {59,66,82}, {136,192,208}, {76,86,106}, {67,76,94,150}, {129,161,193}, {236,239,244}, {129,161,193}, {163,190,140}, {129,161,193}}
        };

        baseDir = ofToDataPath("", true);
        ofDirectory dir(baseDir);
        if (!dir.exists()) dir.create(true);

        splitView = ofGetWidth() > ofGetHeight() * 1.1f;
        refreshFileList();
        if (fileList.empty()) {
            panes[0].fileName = "left_code.cpp";
            panes[0].buffer = "#include \"ofMain.h\"\n\n// Left Half\nvoid setup() {\n    string msg = \"Split Editor OK!\";\n}\n";
            savePane(0);
            panes[1].fileName = "right_notes.md";
            panes[1].buffer = "# Right Half\n// Tap either half to focus\n";
            savePane(1);
            refreshFileList();
        } else {
            loadFileIntoPane(0, 0);
            loadFileIntoPane(1, fileList.size() > 1 ? 1 : 0);
        }
        layoutUI();
    }

    void layoutUI() {
        float w = ofGetWidth();
        float h = ofGetHeight();
        uiScale = ofClamp(std::min(w / 360.0f, h / 420.0f), 0.85f, 1.25f);
        float pad = 12.0f * uiScale;
        float gap = 8.0f * uiScale;
        float headerH = 70.0f * uiScale;
        float footerH = 68.0f * uiScale;
        float touchScale = std::max(1.0f, uiScale);

        newNoteButton.set(w - pad - 86.0f * uiScale, 7.0f * uiScale, 86.0f * uiScale, 56.0f * touchScale);
        settingsDoneButton.set(w - pad - 94.0f * uiScale, 7.0f * uiScale, 94.0f * uiScale, 56.0f * touchScale);
        float footerY = h - footerH + (footerH - 52.0f * touchScale) * 0.5f;
        float footerW = (w - 2.0f * pad - 2.0f * gap) / 3.0f;
        for (int i = 0; i < 3; ++i) {
            footerButtons[i].set(pad + i * (footerW + gap), footerY, footerW, 52.0f * touchScale);
        }

        float contentX = pad;
        float contentY = headerH;
        float contentW = std::max(1.0f, w - 2.0f * pad);
        float contentH = std::max(1.0f, h - headerH - footerH);
        if (splitView && w > h * 1.1f) {
            float paneW = (contentW - gap) * 0.5f;
            panes[0].box.set(contentX, contentY, paneW, contentH);
            panes[1].box.set(contentX + paneW + gap, contentY, paneW, contentH);
        } else if (splitView) {
            float paneH = (contentH - gap) * 0.5f;
            panes[0].box.set(contentX, contentY, contentW, paneH);
            panes[1].box.set(contentX, contentY + paneH + gap, contentW, paneH);
        } else {
            panes[activePane].box.set(contentX, contentY, contentW, contentH);
            panes[1 - activePane].box.set(0, 0, 0, 0);
        }

        float settingsTop = headerH + 8.0f * uiScale;
        float settingsBottom = h - footerH - 8.0f * uiScale;
        settingsViewport.set(pad, settingsTop, contentW, std::max(1.0f, settingsBottom - settingsTop));
        const int rowCount = 13;
        const float rowH = 54.0f * touchScale;
        const float rowGap = 6.0f * uiScale;
        float totalH = rowCount * rowH + (rowCount - 1) * rowGap;
        float maxScroll = std::max(0.0f, totalH - settingsViewport.height);
        settingsScrollY = ofClamp(settingsScrollY, 0.0f, maxScroll);
        settingRows.resize(rowCount);
        settingMinusButtons.resize(rowCount);
        settingPlusButtons.resize(rowCount);
        for (int i = 0; i < rowCount; ++i) {
            float y = settingsTop + i * (rowH + rowGap) - settingsScrollY;
            settingRows[i].set(pad, y, contentW, rowH);
            settingMinusButtons[i].set(w - pad - 106.0f * touchScale, y + (rowH - 48.0f * touchScale) * 0.5f, 48.0f * touchScale, 48.0f * touchScale);
            settingPlusButtons[i].set(w - pad - 52.0f * touchScale, y + (rowH - 48.0f * touchScale) * 0.5f, 48.0f * touchScale, 48.0f * touchScale);
        }
    }

    void refreshFileList() {
        fileList.clear();
        ofDirectory dir(baseDir);
        dir.listDir();
        dir.sort();
        for (size_t i = 0; i < dir.size(); i++)
            if (dir.getFile(i).isFile()) fileList.push_back(dir.getName(i));
    }

    void loadFileIntoPane(int pIdx, int fIdx) {
        if (fileList.empty()) return;
        int idx = fIdx % static_cast<int>(fileList.size());
        panes[pIdx].fileIndex = idx;
        panes[pIdx].fileName = fileList[idx];
        string path = ofFilePath::join(baseDir, panes[pIdx].fileName);
        if (ofFile::doesFileExist(path)) {
            panes[pIdx].buffer = ofBufferFromFile(path).getText();
            panes[pIdx].scrollY = 0.0f;
            setStatus("Opened " + panes[pIdx].fileName);
        }
    }

    void savePane(int pIdx) {
        string path = ofFilePath::join(baseDir, panes[pIdx].fileName);
        ofBuffer buf(panes[pIdx].buffer.data(), panes[pIdx].buffer.size());
        ofBufferToFile(path, buf, false);
    }

    void saveAllPanes() { savePane(0); savePane(1); setStatus("Saved both halves"); }

    void createNewFileInActive() {
        int n = 1;
        string name;
        while (true) {
            name = "note_" + ofToString(n++) + ".txt";
            if (!ofFile::doesFileExist(ofFilePath::join(baseDir, name))) break;
        }
        panes[activePane].fileName = name;
        panes[activePane].buffer = "// " + name + "\n";
        panes[activePane].scrollY = 0.0f;
        savePane(activePane);
        refreshFileList();
        for (size_t i = 0; i < fileList.size(); ++i) {
            if (fileList[i] == name) {
                panes[activePane].fileIndex = static_cast<int>(i);
                break;
            }
        }
        setStatus("Created " + name);
    }

    void cycleNextFileInActive() {
        refreshFileList();
        if (!fileList.empty()) loadFileIntoPane(activePane, panes[activePane].fileIndex + 1);
    }

    void swapHalves() {
        std::swap(panes[0].fileName, panes[1].fileName);
        std::swap(panes[0].fileIndex, panes[1].fileIndex);
        std::swap(panes[0].buffer, panes[1].buffer);
        std::swap(panes[0].scrollY, panes[1].scrollY);
        setStatus("Swapped Left <-> Right");
    }

    void mirrorActiveToOther() {
        int other = 1 - activePane;
        panes[other].buffer = panes[activePane].buffer;
        savePane(other);
        setStatus("Copied to other half");
    }
    string getIndentUnit() {
        return useTabs ? "\t" : string(static_cast<size_t>(indentSpaces), ' ');
    }

    void insertIndent() { panes[activePane].buffer += getIndentUnit(); }

    void handleNewline() {
        string& buf = panes[activePane].buffer;
        if (!autoIndent) { buf += '\n'; return; }
        size_t start = buf.find_last_of('\n');
        start = (start == string::npos) ? 0 : start + 1;
        string line = buf.substr(start);
        string lead;
        for (char c : line) { if (c == ' ' || c == '\t') lead += c; else break; }
        size_t last = line.find_last_not_of(" \t\r");
        bool extra = (last != string::npos && (line[last] == '{' || line[last] == ':'));
        buf += '\n' + lead + (extra ? getIndentUnit() : "");
    }

    void pasteClipboard() {
        string clip = ofGetWindowPtr()->getClipboardString();
        if (!clip.empty()) { panes[activePane].buffer += clip; setStatus("Pasted text"); }
    }

    void triggerAndroidKeyboard() {
#ifdef TARGET_ANDROID
        JNIEnv* env = ofGetJNIEnv();
        jobject act = ofGetOFActivityObject();
        if (env && act) {
            jclass cls = env->GetObjectClass(act);
            jmethodID mid = env->GetMethodID(cls, "showSoftKeyboard", "()V");
            if (mid) env->CallVoidMethod(act, mid);
            env->DeleteLocalRef(cls);
        }
#endif
    }

    void setStatus(const string& msg) { statusMessage = msg; statusTimer = 4.0f; }

    ofColor getStyledLineColor(const string& line, const EditorTheme& th) {
        if (!syntaxHighlighting) return th.textColor;
        size_t first = line.find_first_not_of(" \t");
        if (first == string::npos) return th.textColor;
        string t = line.substr(first);
        if (t.rfind("//", 0) == 0 || t.rfind("/*", 0) == 0) return th.commentColor;
        if (t.rfind("#", 0) == 0) return th.keywordColor;
        if (t.find('"') != string::npos) return th.stringColor;
        for (const auto& kw : {"void ", "int ", "float ", "bool ", "string ", "class ", "return", "if ", "for "})
            if (t.find(kw) != string::npos) return th.keywordColor;
        return th.textColor;
    }

    void update() override {
        layoutUI();
        if (statusTimer > 0.0f) statusTimer -= ofGetLastFrameTime();
    }

    void drawText(const string& text, float x, float y, float scale, const ofColor& color) {
        ofPushMatrix();
        ofTranslate(x, y);
        ofScale(scale, scale);
        ofSetColor(color);
        ofDrawBitmapString(text, 0, 0);
        ofPopMatrix();
    }

    void drawButton(const ofRectangle& box, const string& label, const EditorTheme& th, bool primary = false) {
        ofSetColor(primary ? th.activeBorder : th.headerBg);
        ofDrawRectRounded(box, 10.0f * uiScale);
        ofNoFill();
        ofSetLineWidth(2.0f * uiScale);
        ofSetColor(primary ? th.activeBorder : th.inactiveBorder);
        ofDrawRectRounded(box, 10.0f * uiScale);
        ofSetLineWidth(1.0f);
        ofFill();
        float labelScale = 1.45f * uiScale;
        float maxTextWidth = box.width - 20.0f * uiScale;
        float estimatedTextWidth = label.size() * 8.0f * labelScale;
        if (estimatedTextWidth > maxTextWidth) labelScale *= maxTextWidth / estimatedTextWidth;
        drawText(label, box.x + 10.0f * uiScale, box.y + box.height * 0.5f + 5.0f * uiScale,
                 labelScale, primary ? th.appBg : th.textColor);
    }

    string activeNoteLabel() const {
        return (activePane == 0 ? "Left note: " : "Right note: ") + panes[activePane].fileName;
    }

    void drawHeader(const EditorTheme& th, bool inSettings) {
        float w = ofGetWidth();
        ofSetColor(th.headerBg);
        ofDrawRectangle(0, 0, w, 70.0f * uiScale);
        drawText(inSettings ? "Settings" : "OmniNote", 12.0f * uiScale, 28.0f * uiScale,
                 2.0f * uiScale, th.textColor);
        if (!inSettings) {
            string subtitle = statusTimer > 0.0f && !statusMessage.empty() ? statusMessage : activeNoteLabel();
            float maxTextWidth = newNoteButton.x - 20.0f * uiScale;
            size_t maxCharacters = static_cast<size_t>(maxTextWidth / (8.0f * 1.25f * uiScale));
            if (subtitle.size() > maxCharacters && maxCharacters > 3) {
                subtitle = subtitle.substr(0, maxCharacters - 3) + "...";
            }
            drawText(subtitle, 12.0f * uiScale, 54.0f * uiScale, 1.25f * uiScale, th.lineNumColor);
            drawButton(newNoteButton, "+ Note", th, true);
        } else {
            drawButton(settingsDoneButton, "Done", th, true);
        }
    }

    void drawPane(int idx, const EditorTheme& th) {
        EditorPane& p = panes[idx];
        if (p.box.width <= 0 || p.box.height <= 0) return;
        bool isActive = idx == activePane;
        float scale = fontScale / 100.0f;
        float charW = 8.0f * scale;
        float lineH = 18.0f * scale;
        float headerH = 40.0f * uiScale;
        int tabW = indentSpaces;

        ofSetColor(th.paneBg);
        ofDrawRectRounded(p.box, 8.0f * uiScale);
        ofSetColor(isActive ? th.activeBorder : th.headerBg);
        ofDrawRectRounded(p.box.x, p.box.y, p.box.width, headerH, 8.0f * uiScale);
        drawText((idx == 0 ? "LEFT | " : "RIGHT | ") + p.fileName + (isActive ? " | Active" : ""),
                 p.box.x + 10.0f * uiScale, p.box.y + 26.0f * uiScale, 1.35f * uiScale,
                 isActive ? th.appBg : th.textColor);

        string cursor = (isActive && static_cast<int>(ofGetElapsedTimef() * 2.0f) % 2 == 0) ? "_" : "";
        string display = p.buffer + cursor;
        float gutterW = lineNumbers ? 42.0f * scale : 12.0f * scale;
        int maxCols = std::max(8, static_cast<int>((p.box.width - gutterW - 24.0f * uiScale) / charW));

        vector<string> lines, nums;
        vector<bool> cursorLine;
        int ln = 1;
        string cur;
        bool firstSub = true;

        for (char c : display) {
            if (c == '\n') {
                lines.push_back(cur);
                nums.push_back(firstSub ? ofToString(ln) : "");
                cursorLine.push_back(false);
                cur.clear();
                ln++;
                firstSub = true;
            } else if (c == '\t') {
                int spaces = tabW - (static_cast<int>(cur.size()) % tabW);
                for (int i = 0; i < spaces; ++i) {
                    if (wordWrap && static_cast<int>(cur.size()) >= maxCols) {
                        lines.push_back(cur);
                        nums.push_back(firstSub ? ofToString(ln) : "");
                        cursorLine.push_back(false);
                        cur.clear();
                        firstSub = false;
                    }
                    cur += ' ';
                }
            } else {
                if (wordWrap && static_cast<int>(cur.size()) >= maxCols) {
                    lines.push_back(cur);
                    nums.push_back(firstSub ? ofToString(ln) : "");
                    cursorLine.push_back(false);
                    cur.clear();
                    firstSub = false;
                }
                cur += c;
            }
        }
        lines.push_back(cur);
        nums.push_back(firstSub ? ofToString(ln) : "");
        cursorLine.push_back(isActive);

        float viewH = p.box.height - headerH - 12.0f * uiScale;
        float contentH = lines.size() * lineH;
        p.maxScrollY = std::max(0.0f, contentH - viewH);
        p.scrollY = ofClamp(p.scrollY, 0.0f, p.maxScrollY);
        float startY = p.box.y + headerH + 20.0f * uiScale - p.scrollY;

        for (size_t i = 0; i < lines.size(); ++i) {
            float y = startY + i * lineH;
            if (y < p.box.y + headerH + 8.0f * uiScale || y > p.box.y + p.box.height - 4.0f) continue;
            if (cursorLine[i]) {
                ofSetColor(th.activeLineBg);
                ofDrawRectangle(p.box.x + 4.0f * uiScale, y - 13.0f * scale,
                                p.box.width - 8.0f * uiScale, lineH);
            }
            ofPushMatrix();
            ofTranslate(p.box.x + 10.0f * uiScale, y);
            ofScale(scale, scale);
            if (lineNumbers && !nums[i].empty()) {
                ofSetColor(th.lineNumColor);
                ofDrawBitmapString(nums[i], 0, 0);
            }
            ofSetColor(getStyledLineColor(lines[i], th));
            ofDrawBitmapString(lines[i], gutterW / scale, 0);
            ofPopMatrix();
        }

        ofNoFill();
        ofSetLineWidth(isActive ? 2.5f * uiScale : 1.5f * uiScale);
        ofSetColor(isActive ? th.activeBorder : th.inactiveBorder);
        ofDrawRectRounded(p.box, 8.0f * uiScale);
        ofSetLineWidth(1.0f);
        ofFill();
    }

    string settingValue(int index) const {
        switch (index) {
            case 0: return themeIndex == 0 ? "High contrast" : themes[themeIndex].name;
            case 1: return splitView ? "On" : "Off";
            case 2: return syntaxHighlighting ? "On" : "Off";
            case 3: return lineNumbers ? "On" : "Off";
            case 4: return wordWrap ? "On" : "Off";
            case 5: return autoIndent ? "On" : "Off";
            case 6: return useTabs ? "Tabs" : "Spaces";
            case 7: return ofToString(fontScale) + "%";
            case 8: return ofToString(indentSpaces) + " spaces";
            case 9: return "Activate";
            case 10: return "Copy";
            case 11: return "Paste";
            case 12: return "Open";
            default: return "";
        }
    }

    void drawSettings(const EditorTheme& th) {
        static const string labels[] = {
            "Color theme", "Split view", "Syntax colors", "Line numbers", "Wrap long lines",
            "Auto-indent", "Indent style", "Editor text size", "Indent width",
            "Swap notes", "Copy active note", "Paste clipboard", "Show keyboard"
        };
        ofBackground(th.appBg);
        drawHeader(th, true);
        for (int i = 0; i < static_cast<int>(settingRows.size()); ++i) {
            const ofRectangle& row = settingRows[i];
            if (row.y < settingsViewport.y || row.y + row.height > settingsViewport.getBottom()) continue;
            ofSetColor(th.paneBg);
            ofDrawRectRounded(row, 8.0f * uiScale);
            ofNoFill();
            ofSetLineWidth(i == focusedSetting ? 2.5f * uiScale : 1.5f * uiScale);
            ofSetColor(i == focusedSetting ? th.activeBorder : th.inactiveBorder);
            ofDrawRectRounded(row, 8.0f * uiScale);
            ofSetLineWidth(1.0f);
            ofFill();

            drawText(labels[i], row.x + 10.0f * uiScale, row.y + row.height * 0.5f + 5.0f * uiScale,
                     1.2f * uiScale, th.textColor);
            if (i == 7 || i == 8) {
                drawText(settingValue(i), row.x + row.width - 154.0f * uiScale,
                         row.y + row.height * 0.5f + 5.0f * uiScale, 1.25f * uiScale, th.lineNumColor);
                drawButton(settingMinusButtons[i], "-", th);
                drawButton(settingPlusButtons[i], "+", th, true);
            } else {
                string value = settingValue(i);
                float textX = row.x + row.width - (value.size() * 8.0f * 1.25f * uiScale) - 16.0f * uiScale;
                drawText(value, std::max(row.x + row.width * 0.55f, textX),
                         row.y + row.height * 0.5f + 5.0f * uiScale, 1.25f * uiScale, th.activeBorder);
            }
        }
        ofSetColor(th.lineNumColor);
        ofDrawRectangle(ofGetWidth() - 5.0f * uiScale, settingsViewport.y, 3.0f * uiScale, settingsViewport.height);
        float totalH = 13.0f * 54.0f * std::max(1.0f, uiScale) + 12.0f * 6.0f * uiScale;
        if (totalH > settingsViewport.height) {
            float thumbH = std::max(30.0f * uiScale, settingsViewport.height * settingsViewport.height / totalH);
            float maxScroll = totalH - settingsViewport.height;
            float thumbY = settingsViewport.y + settingsScrollY / maxScroll * (settingsViewport.height - thumbH);
            ofSetColor(th.activeBorder);
            ofDrawRectRounded(ofGetWidth() - 5.0f * uiScale, thumbY, 3.0f * uiScale, thumbH, 2.0f * uiScale);
        }
    }

    void draw() override {
        const EditorTheme& th = themes[ofClamp(themeIndex, 0, static_cast<int>(themes.size()) - 1)];
        ofBackground(th.appBg);
        if (settingsOpen) {
            drawSettings(th);
            return;
        }
        drawHeader(th, false);
        if (splitView) {
            drawPane(0, th);
            drawPane(1, th);
        } else {
            drawPane(activePane, th);
        }
        ofSetColor(th.headerBg);
        ofDrawRectangle(0, ofGetHeight() - 68.0f * uiScale, ofGetWidth(), 68.0f * uiScale);
        drawButton(footerButtons[0], "Notes", th);
        drawButton(footerButtons[1], "Options", th);
        drawButton(footerButtons[2], "Save", th, true);
    }

    void activateSetting(int index, int x, int y) {
        switch (index) {
            case 0:
                themeIndex = (themeIndex + 1) % static_cast<int>(themes.size());
                break;
            case 1: splitView = !splitView; break;
            case 2: syntaxHighlighting = !syntaxHighlighting; break;
            case 3: lineNumbers = !lineNumbers; break;
            case 4: wordWrap = !wordWrap; break;
            case 5: autoIndent = !autoIndent; break;
            case 6: useTabs = !useTabs; break;
            case 7:
                if (settingMinusButtons[index].inside(x, y)) fontScale = std::max(100, fontScale - 10);
                else fontScale = std::min(250, fontScale + 10);
                break;
            case 8:
                if (settingMinusButtons[index].inside(x, y)) indentSpaces = std::max(1, indentSpaces - 1);
                else indentSpaces = std::min(8, indentSpaces + 1);
                break;
            case 9: swapHalves(); break;
            case 10: mirrorActiveToOther(); break;
            case 11: pasteClipboard(); break;
            case 12: triggerAndroidKeyboard(); break;
            default: break;
        }
        layoutUI();
    }

    void keyPressed(int key) override {
        if (key == OF_KEY_F1) { settingsOpen = !settingsOpen; return; }
        if (key == OF_KEY_ESC && settingsOpen) { settingsOpen = false; return; }
        if (settingsOpen && (key == OF_KEY_UP || key == OF_KEY_DOWN || key == OF_KEY_TAB)) {
            int direction = key == OF_KEY_UP ? -1 : 1;
            focusedSetting = (focusedSetting + direction + 13) % 13;
            const ofRectangle& focusedRow = settingRows[focusedSetting];
            if (focusedRow.y < settingsViewport.y) settingsScrollY -= settingsViewport.y - focusedRow.y;
            if (focusedRow.getBottom() > settingsViewport.getBottom()) settingsScrollY += focusedRow.getBottom() - settingsViewport.getBottom();
            layoutUI();
            return;
        }
        if (settingsOpen && (key == OF_KEY_RETURN || key == ' ')) {
            const ofRectangle& plus = settingPlusButtons[focusedSetting];
            activateSetting(focusedSetting, static_cast<int>(plus.x + 1), static_cast<int>(plus.y + 1));
            return;
        }
        if (settingsOpen && (key == OF_KEY_LEFT || key == OF_KEY_RIGHT) && focusedSetting >= 7 && focusedSetting <= 8) {
            bool decrease = key == OF_KEY_LEFT;
            if (focusedSetting == 7) fontScale = ofClamp(fontScale + (decrease ? -10 : 10), 100, 250);
            else indentSpaces = ofClamp(indentSpaces + (decrease ? -1 : 1), 1, 8);
            return;
        }
        if (key == OF_KEY_F2) { activePane = 1 - activePane; layoutUI(); return; }
        if (key == OF_KEY_F3) { splitView = !splitView; layoutUI(); return; }
        string& buf = panes[activePane].buffer;
        if (key == OF_KEY_BACKSPACE || key == OF_KEY_DEL) { if (!buf.empty()) buf.pop_back(); }
        else if (key == OF_KEY_RETURN) handleNewline();
        else if (key == OF_KEY_TAB) insertIndent();
        else if (key == OF_KEY_UP) panes[activePane].scrollY -= 30.0f;
        else if (key == OF_KEY_DOWN) panes[activePane].scrollY += 30.0f;
        else if (key >= 32 && key <= 126) buf += static_cast<char>(key);
    }

    void mouseScrolled(int x, int y, float sx, float sy) override {
        if (settingsOpen && settingsViewport.inside(x, y)) {
            settingsScrollY -= sy * 48.0f * uiScale;
            layoutUI();
            return;
        }
        for (int i = 0; i < 2; ++i) {
            if (panes[i].box.inside(x, y)) panes[i].scrollY -= sy * 32.0f * uiScale;
        }
    }

    void mousePressed(int x, int y, int btn) override {
        if (settingsOpen) {
            if (settingsDoneButton.inside(x, y)) {
                settingsOpen = false;
                draggingSettings = false;
                return;
            }
            if (settingsViewport.inside(x, y)) {
                draggingSettings = true;
                settingsDidScroll = false;
                lastSettingsTouchY = y;
            }
            return;
        }

        if (newNoteButton.inside(x, y)) { createNewFileInActive(); return; }
        if (footerButtons[0].inside(x, y)) { cycleNextFileInActive(); return; }
        if (footerButtons[1].inside(x, y)) { settingsOpen = true; settingsScrollY = 0.0f; layoutUI(); return; }
        if (footerButtons[2].inside(x, y)) { saveAllPanes(); return; }

        for (int i = 0; i < 2; ++i) {
            if (panes[i].box.inside(x, y)) {
                activePane = i;
                panes[i].isDragging = true;
                panes[i].didDragMove = false;
                panes[i].lastTouchY = y;
                break;
            }
        }
    }

    void mouseDragged(int x, int y, int btn) override {
        if (settingsOpen && draggingSettings) {
            float dy = y - lastSettingsTouchY;
            if (std::abs(dy) > 6.0f * uiScale) settingsDidScroll = true;
            settingsScrollY -= dy;
            lastSettingsTouchY = y;
            layoutUI();
            return;
        }
        for (int i = 0; i < 2; ++i) {
            if (panes[i].isDragging) {
                float dy = y - panes[i].lastTouchY;
                if (std::abs(dy) > 4.0f) panes[i].didDragMove = true;
                panes[i].scrollY -= dy;
                panes[i].lastTouchY = y;
            }
        }
    }

    void mouseReleased(int x, int y, int btn) override {
        if (settingsOpen && draggingSettings) {
            if (!settingsDidScroll) {
                for (int i = 0; i < static_cast<int>(settingRows.size()); ++i) {
                    if (settingRows[i].inside(x, y)) {
                        focusedSetting = i;
                        activateSetting(i, x, y);
                        break;
                    }
                }
            }
            draggingSettings = false;
            settingsDidScroll = false;
            return;
        }
        for (int i = 0; i < 2; ++i) {
            if (panes[i].isDragging && !panes[i].didDragMove && panes[i].box.inside(x, y)) triggerAndroidKeyboard();
            panes[i].isDragging = false;
        }
    }

    void windowResized(int w, int h) override { layoutUI(); }
};

#ifdef TARGET_ANDROID
shared_ptr<ofApp> *ofapp;
shared_ptr<ofAppBaseWindow> baseWindow;

int main(int argc, char **argv) {
    ofxAndroidWindowSettings settings;
    settings.glesVersion = 2;
    settings.setSize(1280, 800);
    settings.windowMode = OF_WINDOW;
    settings.preserveContextOnPause = true;
    baseWindow = ofCreateWindow(settings);
    ofapp = new shared_ptr<ofApp>(new ofApp());
    ofRunApp(baseWindow, *ofapp);
    return 0;
}

void ofAndroidApplicationInit() {}

void ofAndroidActivityInit() {
    main(0, nullptr);
}

extern "C" JNIEXPORT void JNICALL
Java_cc_openframeworks_OFAndroid_init(JNIEnv*, jclass) {
    ofAndroidApplicationInit();
}

extern "C" JNIEXPORT void JNICALL
Java_cc_openframeworks_OFAndroid_onCreate(JNIEnv*, jclass) {
    ofAndroidActivityInit();
}
#else
int main() {
    ofSetupOpenGL(1280, 800, OF_WINDOW);
    ofRunApp(new ofApp());
    return 0;
}
#endif
