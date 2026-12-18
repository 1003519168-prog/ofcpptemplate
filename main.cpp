#include "ofMain.h"
#include <algorithm>
#include <cmath>
#include <sstream>

#ifdef TARGET_ANDROID
#include "ofxAndroid.h"
#include "ofWindowSettings.h"
#include <jni.h>
#endif

struct EditorTheme {
    string name;
    ofColor appBg, paneBg, headerBg, activeBorder, inactiveBorder;
    ofColor activeLineBg, lineNumColor, textColor, keywordColor, stringColor, commentColor;
};

struct VisualLine {
    string text;
    string lineNumLabel;
    size_t startIndex = 0;
    size_t endIndex = 0;
    bool hasCursor = false;
};

struct EditorPane {
    string fileName = "notes.txt";
    int fileIndex = 0;
    string buffer;
    size_t cursorPos = 0;
    vector<string> undoStack;
    vector<string> redoStack;
    vector<VisualLine> cachedLines;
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
    bool exportModalOpen = false;
    bool smartFormatExport = true;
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
    int fontScale = 175;

    string exportNameInput = "main.cpp";
    vector<EditorTheme> themes;
    vector<string> fileList;
    string baseDir, statusMessage;
    float statusTimer = 0.0f;
    float uiScale = 1.15f;
    float settingsScrollY = 0.0f;
    float lastSettingsTouchY = 0.0f;

    ofRectangle newNoteButton;
    ofRectangle footerButtons[4];
    ofRectangle settingsDoneButton;
    ofRectangle settingsViewport;
    ofRectangle modalBox, modalInputBox, modalCancelBtn, modalConfirmBtn;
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
            panes[0].fileName = "main.cpp";
            panes[0].buffer = "#include \"ofMain.h\"\n\n// Smart Indent + Big UI Ready!\nvoid setup() {\n    string msg = \"Type { + Enter or } to test smart indent\";\n}\n";
            panes[0].cursorPos = panes[0].buffer.size();
            savePane(0);

            panes[1].fileName = "notes.txt";
            panes[1].buffer = "# OmniNote Pro\n\nTap 'Export As' to save as ANY filename & extension.\n";
            panes[1].cursorPos = panes[1].buffer.size();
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
        uiScale = ofClamp(std::min(w / 320.0f, h / 380.0f), 1.0f, 1.45f);
        float pad = 12.0f * uiScale;
        float gap = 8.0f * uiScale;
        float headerH = 78.0f * uiScale;
        float footerH = 76.0f * uiScale;
        float touchScale = std::max(1.1f, uiScale);

        newNoteButton.set(w - pad - 96.0f * uiScale, 9.0f * uiScale, 96.0f * uiScale, 60.0f * touchScale);
        settingsDoneButton.set(w - pad - 104.0f * uiScale, 9.0f * uiScale, 104.0f * uiScale, 60.0f * touchScale);

        float footerY = h - footerH + (footerH - 58.0f * touchScale) * 0.5f;
        float footerW = (w - 2.0f * pad - 3.0f * gap) / 4.0f;
        for (int i = 0; i < 4; ++i) {
            footerButtons[i].set(pad + i * (footerW + gap), footerY, footerW, 58.0f * touchScale);
        }

        float mw = std::min(w - 24.0f * uiScale, 480.0f * uiScale);
        float mh = 230.0f * touchScale;
        modalBox.set((w - mw) * 0.5f, (h - mh) * 0.35f, mw, mh);
        modalInputBox.set(modalBox.x + 16.0f * uiScale, modalBox.y + 80.0f * touchScale, mw - 32.0f * uiScale, 54.0f * touchScale);
        float mBtnW = (mw - 44.0f * uiScale) * 0.5f;
        float mBtnY = modalBox.getBottom() - 68.0f * touchScale;
        modalCancelBtn.set(modalBox.x + 16.0f * uiScale, mBtnY, mBtnW, 52.0f * touchScale);
        modalConfirmBtn.set(modalCancelBtn.getRight() + 12.0f * uiScale, mBtnY, mBtnW, 52.0f * touchScale);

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
        const int rowCount = 15;
        const float rowH = 64.0f * touchScale;
        const float rowGap = 8.0f * uiScale;
        float totalH = rowCount * rowH + (rowCount - 1) * rowGap;
        float maxScroll = std::max(0.0f, totalH - settingsViewport.height);
        settingsScrollY = ofClamp(settingsScrollY, 0.0f, maxScroll);
        settingRows.resize(rowCount);
        settingMinusButtons.resize(rowCount);
        settingPlusButtons.resize(rowCount);
        for (int i = 0; i < rowCount; ++i) {
            float y = settingsTop + i * (rowH + rowGap) - settingsScrollY;
            settingRows[i].set(pad, y, contentW, rowH);
            settingMinusButtons[i].set(w - pad - 118.0f * touchScale, y + (rowH - 54.0f * touchScale) * 0.5f, 54.0f * touchScale, 54.0f * touchScale);
            settingPlusButtons[i].set(w - pad - 58.0f * touchScale, y + (rowH - 54.0f * touchScale) * 0.5f, 54.0f * touchScale, 54.0f * touchScale);
        }
    }
    void pushUndo(int pIdx) {
        EditorPane& p = panes[pIdx];
        if (!p.undoStack.empty() && p.undoStack.back() == p.buffer) return;
        p.undoStack.push_back(p.buffer);
        if (p.undoStack.size() > 60) p.undoStack.erase(p.undoStack.begin());
        p.redoStack.clear();
    }

    void undoEdit() {
        EditorPane& p = panes[activePane];
        if (p.undoStack.empty()) { setStatus("Nothing to undo"); return; }
        p.redoStack.push_back(p.buffer);
        p.buffer = p.undoStack.back();
        p.undoStack.pop_back();
        p.cursorPos = std::min(p.cursorPos, p.buffer.size());
        setStatus("Undo");
    }

    void redoEdit() {
        EditorPane& p = panes[activePane];
        if (p.redoStack.empty()) { setStatus("Nothing to redo"); return; }
        p.undoStack.push_back(p.buffer);
        p.buffer = p.redoStack.back();
        p.redoStack.pop_back();
        p.cursorPos = std::min(p.cursorPos, p.buffer.size());
        setStatus("Redo");
    }

    void insertTextAtCursor(const string& str) {
        EditorPane& p = panes[activePane];
        pushUndo(activePane);
        p.cursorPos = std::min(p.cursorPos, p.buffer.size());
        p.buffer.insert(p.cursorPos, str);
        p.cursorPos += str.size();
    }

    string getIndentUnit() {
        return useTabs ? "\t" : string(static_cast<size_t>(indentSpaces), ' ');
    }

    void insertIndent() { insertTextAtCursor(getIndentUnit()); }

    void handleSmartChar(char ch) {
        EditorPane& p = panes[activePane];
        p.cursorPos = std::min(p.cursorPos, p.buffer.size());

        if (autoIndent && ch == '}') {
            size_t lineStart = (p.cursorPos == 0) ? string::npos : p.buffer.find_last_of('\n', p.cursorPos - 1);
            lineStart = (lineStart == string::npos) ? 0 : lineStart + 1;
            string beforeCursor = p.buffer.substr(lineStart, p.cursorPos - lineStart);

            bool onlyWhitespace = !beforeCursor.empty() &&
                                  beforeCursor.find_first_not_of(" \t") == string::npos;
            if (onlyWhitespace) {
                pushUndo(activePane);
                size_t removeCount = 0;
                if (beforeCursor.back() == '\t') {
                    removeCount = 1;
                } else {
                    size_t trailingSpaces = 0;
                    for (int i = static_cast<int>(beforeCursor.size()) - 1; i >= 0; --i) {
                        if (beforeCursor[i] == ' ') trailingSpaces++;
                        else break;
                    }
                    removeCount = std::min(trailingSpaces, static_cast<size_t>(indentSpaces));
                }
                p.buffer.erase(p.cursorPos - removeCount, removeCount);
                p.cursorPos -= removeCount;
                p.buffer.insert(p.cursorPos, 1, '}');
                p.cursorPos++;
                return;
            }
        }
        insertTextAtCursor(string(1, ch));
    }

    void handleNewline() {
        EditorPane& p = panes[activePane];
        if (!autoIndent) { insertTextAtCursor("\n"); return; }

        size_t pos = std::min(p.cursorPos, p.buffer.size());
        size_t start = (pos == 0) ? string::npos : p.buffer.find_last_of('\n', pos - 1);
        start = (start == string::npos) ? 0 : start + 1;
        string lineBefore = p.buffer.substr(start, pos - start);

        string lead;
        for (char c : lineBefore) {
            if (c == ' ' || c == '\t') lead += c;
            else break;
        }

        size_t lastNonSpace = lineBefore.find_last_not_of(" \t\r");
        char lastChar = (lastNonSpace != string::npos) ? lineBefore[lastNonSpace] : '\0';
        bool opensBlock = (lastChar == '{' || lastChar == '[' || lastChar == '(' || lastChar == ':');

        size_t nextNonSpace = p.buffer.find_first_not_of(" \t\r", pos);
        char nextChar = (nextNonSpace != string::npos) ? p.buffer[nextNonSpace] : '\0';
        bool closesBlockImmediately = (lastChar == '{' && nextChar == '}') ||
                                      (lastChar == '[' && nextChar == ']') ||
                                      (lastChar == '(' && nextChar == ')');

        pushUndo(activePane);
        if (closesBlockImmediately) {
            string inner = "\n" + lead + getIndentUnit();
            string outer = "\n" + lead;
            p.buffer.insert(pos, inner + outer);
            p.cursorPos = pos + inner.size();
        } else {
            string insertion = "\n" + lead + (opensBlock ? getIndentUnit() : "");
            p.buffer.insert(pos, insertion);
            p.cursorPos = pos + insertion.size();
        }
    }

    void deleteBeforeCursor() {
        EditorPane& p = panes[activePane];
        if (p.cursorPos == 0 || p.buffer.empty()) return;
        pushUndo(activePane);

        if (autoIndent && !useTabs && indentSpaces > 1) {
            size_t lineStart = p.buffer.find_last_of('\n', p.cursorPos - 1);
            lineStart = (lineStart == string::npos) ? 0 : lineStart + 1;
            string prefix = p.buffer.substr(lineStart, p.cursorPos - lineStart);
            if (!prefix.empty() && prefix.find_first_not_of(' ') == string::npos) {
                size_t rem = prefix.size() % static_cast<size_t>(indentSpaces);
                size_t toDel = (rem == 0) ? static_cast<size_t>(indentSpaces) : rem;
                toDel = std::min(toDel, prefix.size());
                p.buffer.erase(p.cursorPos - toDel, toDel);
                p.cursorPos -= toDel;
                return;
            }
        }

        p.buffer.erase(p.cursorPos - 1, 1);
        p.cursorPos--;
    }

    void deleteAfterCursor() {
        EditorPane& p = panes[activePane];
        if (p.cursorPos >= p.buffer.size()) return;
        pushUndo(activePane);
        p.buffer.erase(p.cursorPos, 1);
    }

    void moveCursorHorizontal(int delta) {
        EditorPane& p = panes[activePane];
        if (delta < 0 && p.cursorPos > 0) p.cursorPos--;
        else if (delta > 0 && p.cursorPos < p.buffer.size()) p.cursorPos++;
    }

    void moveCursorVertical(int delta) {
        EditorPane& p = panes[activePane];
        if (p.cachedLines.empty()) return;
        int curLineIdx = 0;
        size_t colOffset = 0;
        for (int i = 0; i < static_cast<int>(p.cachedLines.size()); ++i) {
            if (p.cursorPos >= p.cachedLines[i].startIndex && p.cursorPos <= p.cachedLines[i].endIndex) {
                curLineIdx = i;
                colOffset = p.cursorPos - p.cachedLines[i].startIndex;
                break;
            }
        }
        int targetLine = ofClamp(curLineIdx + delta, 0, static_cast<int>(p.cachedLines.size()) - 1);
        size_t lineLen = p.cachedLines[targetLine].endIndex - p.cachedLines[targetLine].startIndex;
        p.cursorPos = p.cachedLines[targetLine].startIndex + std::min(colOffset, lineLen);
    }
    string escapeHtml(const string& s) {
        string out;
        for (char c : s) {
            if (c == '&') out += "&amp;";
            else if (c == '<') out += "&lt;";
            else if (c == '>') out += "&gt;";
            else if (c == '"') out += "&quot;";
            else out += c;
        }
        return out;
    }

    string escapeJson(const string& s) {
        string out;
        for (char c : s) {
            if (c == '"') out += "\\\"";
            else if (c == '\\') out += "\\\\";
            else if (c == '\n') out += "\\n";
            else if (c == '\r') out += "\\r";
            else if (c == '\t') out += "\\t";
            else out += c;
        }
        return out;
    }

    string escapeCsv(const string& s) {
        string out = "\"";
        for (char c : s) {
            if (c == '"') out += "\"\"";
            else out += c;
        }
        out += "\"";
        return out;
    }

    void openExportModal() {
        exportNameInput = panes[activePane].fileName;
        exportModalOpen = true;
        triggerAndroidKeyboard();
    }

    void executeCustomExport() {
        string outName = ofTrim(exportNameInput);
        if (outName.empty()) outName = "untitled.txt";
        ofStringReplace(outName, "/", "_");
        ofStringReplace(outName, "\\", "_");

        EditorPane& p = panes[activePane];
        string ext = ofToLower(ofFilePath::getFileExt(outName));
        string outPath = ofFilePath::join(baseDir, outName);

        string payload = p.buffer;
        if (smartFormatExport) {
            if (ext == "html" || ext == "htm") {
                payload = "<!DOCTYPE html>\n<html><head><meta charset=\"utf-8\"><title>" + escapeHtml(outName) +
                          "</title><style>body{background:#12151c;color:#eef2f7;font-family:monospace;padding:24px;white-space:pre-wrap;}</style></head><body>" +
                          escapeHtml(p.buffer) + "</body></html>\n";
            } else if (ext == "json") {
                int lineCount = static_cast<int>(std::count(p.buffer.begin(), p.buffer.end(), '\n')) + 1;
                payload = "{\n  \"fileName\": \"" + escapeJson(outName) + "\",\n"
                          "  \"lines\": " + ofToString(lineCount) + ",\n"
                          "  \"characters\": " + ofToString(p.buffer.size()) + ",\n"
                          "  \"content\": \"" + escapeJson(p.buffer) + "\"\n}\n";
            } else if (ext == "csv") {
                payload = "line_number,content\n";
                std::stringstream ss(p.buffer);
                string line;
                int row = 1;
                while (std::getline(ss, line)) {
                    payload += ofToString(row++) + "," + escapeCsv(line) + "\n";
                }
            }
        }

        ofBuffer buf(payload.data(), payload.size());
        bool ok = ofBufferToFile(outPath, buf, false);
        if (ok) {
            p.fileName = outName;
            refreshFileList();
            for (size_t i = 0; i < fileList.size(); ++i) {
                if (fileList[i] == outName) { p.fileIndex = static_cast<int>(i); break; }
            }
            setStatus("Exported: " + outName);
        } else {
            setStatus("Failed: " + outName);
        }
        exportModalOpen = false;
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
            panes[pIdx].cursorPos = panes[pIdx].buffer.size();
            panes[pIdx].undoStack.clear();
            panes[pIdx].redoStack.clear();
            panes[pIdx].scrollY = 0.0f;
            setStatus("Opened " + panes[pIdx].fileName);
        }
    }

    void savePane(int pIdx) {
        string path = ofFilePath::join(baseDir, panes[pIdx].fileName);
        ofBuffer buf(panes[pIdx].buffer.data(), panes[pIdx].buffer.size());
        ofBufferToFile(path, buf, false);
    }

    void saveAllPanes() { savePane(0); savePane(1); setStatus("Saved " + panes[0].fileName + " & " + panes[1].fileName); }

    void createNewFileInActive() {
        int n = 1;
        string name;
        while (true) {
            name = "note_" + ofToString(n++) + ".txt";
            if (!ofFile::doesFileExist(ofFilePath::join(baseDir, name))) break;
        }
        panes[activePane].fileName = name;
        panes[activePane].buffer = "";
        panes[activePane].cursorPos = 0;
        panes[activePane].scrollY = 0.0f;
        savePane(activePane);
        refreshFileList();
        for (size_t i = 0; i < fileList.size(); ++i) {
            if (fileList[i] == name) { panes[activePane].fileIndex = static_cast<int>(i); break; }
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
        std::swap(panes[0].cursorPos, panes[1].cursorPos);
        std::swap(panes[0].scrollY, panes[1].scrollY);
        setStatus("Swapped Left <-> Right");
    }

    void mirrorActiveToOther() {
        int other = 1 - activePane;
        panes[other].buffer = panes[activePane].buffer;
        panes[other].cursorPos = panes[other].buffer.size();
        savePane(other);
        setStatus("Copied to other half");
    }

    void pasteClipboard() {
        string clip = ofGetWindowPtr()->getClipboardString();
        if (!clip.empty()) {
            if (exportModalOpen) exportNameInput += clip;
            else insertTextAtCursor(clip);
            setStatus("Pasted text");
        }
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
        for (const auto& kw : {"void ", "int ", "float ", "bool ", "string ", "class ", "return", "if ", "for ", "def ", "import "})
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
        ofSetLineWidth(2.2f * uiScale);
        ofSetColor(primary ? th.activeBorder : th.inactiveBorder);
        ofDrawRectRounded(box, 10.0f * uiScale);
        ofSetLineWidth(1.0f);
        ofFill();
        float labelScale = 1.55f * uiScale;
        float maxTextWidth = box.width - 14.0f * uiScale;
        float estWidth = label.size() * 8.0f * labelScale;
        if (estWidth > maxTextWidth) labelScale *= maxTextWidth / estWidth;
        drawText(label, box.x + 8.0f * uiScale, box.y + box.height * 0.5f + 6.0f * uiScale,
                 labelScale, primary ? th.appBg : th.textColor);
    }

    void drawHeader(const EditorTheme& th, bool inSettings) {
        float w = ofGetWidth();
        ofSetColor(th.headerBg);
        ofDrawRectangle(0, 0, w, 78.0f * uiScale);
        drawText(inSettings ? "Settings" : "OmniNote", 12.0f * uiScale, 32.0f * uiScale, 2.25f * uiScale, th.textColor);
        if (!inSettings) {
            string sub = statusTimer > 0.0f && !statusMessage.empty()
                ? statusMessage
                : ((activePane == 0 ? "L: " : "R: ") + panes[activePane].fileName);
            float maxW = newNoteButton.x - 20.0f * uiScale;
            size_t maxChars = static_cast<size_t>(maxW / (8.0f * 1.35f * uiScale));
            if (sub.size() > maxChars && maxChars > 3) sub = sub.substr(0, maxChars - 3) + "...";
            drawText(sub, 12.0f * uiScale, 60.0f * uiScale, 1.35f * uiScale, th.lineNumColor);
            drawButton(newNoteButton, "+ Note", th, true);
        } else {
            drawButton(settingsDoneButton, "Done", th, true);
        }
    }

    void drawPane(int idx, const EditorTheme& th) {
        EditorPane& p = panes[idx];
        if (p.box.width <= 0 || p.box.height <= 0) return;
        bool isActive = (idx == activePane);
        p.cursorPos = std::min(p.cursorPos, p.buffer.size());

        float scale = fontScale / 100.0f;
        float charW = 8.0f * scale;
        float lineH = 20.0f * scale;
        float headerH = 44.0f * uiScale;
        int tabW = indentSpaces;

        ofSetColor(th.paneBg);
        ofDrawRectRounded(p.box, 8.0f * uiScale);
        ofSetColor(isActive ? th.activeBorder : th.headerBg);
        ofDrawRectRounded(p.box.x, p.box.y, p.box.width, headerH, 8.0f * uiScale);
        drawText((idx == 0 ? "L | " : "R | ") + p.fileName + (isActive ? " [ACTIVE]" : ""),
                 p.box.x + 12.0f * uiScale, p.box.y + 29.0f * uiScale, 1.45f * uiScale,
                 isActive ? th.appBg : th.textColor);

        float gutterW = lineNumbers ? 46.0f * scale : 12.0f * scale;
        int maxCols = std::max(8, static_cast<int>((p.box.width - gutterW - 24.0f * uiScale) / charW));

        p.cachedLines.clear();
        int ln = 1;
        VisualLine curLine;
        curLine.lineNumLabel = "1";
        curLine.startIndex = 0;

        for (size_t i = 0; i <= p.buffer.size(); ++i) {
            if (isActive && i == p.cursorPos) {
                curLine.hasCursor = true;
                if (static_cast<int>(ofGetElapsedTimef() * 2.0f) % 2 == 0) curLine.text += '|';
            }
            if (i == p.buffer.size()) {
                curLine.endIndex = i;
                p.cachedLines.push_back(curLine);
                break;
            }
            char c = p.buffer[i];
            if (c == '\n') {
                curLine.endIndex = i;
                p.cachedLines.push_back(curLine);
                ln++;
                curLine = VisualLine();
                curLine.lineNumLabel = ofToString(ln);
                curLine.startIndex = i + 1;
            } else if (c == '\t') {
                int spaces = tabW - (static_cast<int>(curLine.text.size()) % tabW);
                for (int s = 0; s < spaces; ++s) {
                    if (wordWrap && static_cast<int>(curLine.text.size()) >= maxCols) {
                        curLine.endIndex = i;
                        p.cachedLines.push_back(curLine);
                        curLine = VisualLine();
                        curLine.startIndex = i;
                    }
                    curLine.text += ' ';
                }
            } else {
                if (wordWrap && static_cast<int>(curLine.text.size()) >= maxCols) {
                    curLine.endIndex = i;
                    p.cachedLines.push_back(curLine);
                    curLine = VisualLine();
                    curLine.startIndex = i;
                }
                curLine.text += c;
            }
        }

        float viewH = p.box.height - headerH - 12.0f * uiScale;
        float contentH = p.cachedLines.size() * lineH;
        p.maxScrollY = std::max(0.0f, contentH - viewH);
        p.scrollY = ofClamp(p.scrollY, 0.0f, p.maxScrollY);
        float startY = p.box.y + headerH + 22.0f * uiScale - p.scrollY;

        for (size_t i = 0; i < p.cachedLines.size(); ++i) {
            float y = startY + i * lineH;
            if (y < p.box.y + headerH + 8.0f * uiScale || y > p.box.y + p.box.height - 4.0f) continue;
            if (p.cachedLines[i].hasCursor) {
                ofSetColor(th.activeLineBg);
                ofDrawRectangle(p.box.x + 4.0f * uiScale, y - 14.0f * scale, p.box.width - 8.0f * uiScale, lineH);
            }
            ofPushMatrix();
            ofTranslate(p.box.x + 10.0f * uiScale, y);
            ofScale(scale, scale);
            if (lineNumbers && !p.cachedLines[i].lineNumLabel.empty()) {
                ofSetColor(th.lineNumColor);
                ofDrawBitmapString(p.cachedLines[i].lineNumLabel, 0, 0);
            }
            ofSetColor(getStyledLineColor(p.cachedLines[i].text, th));
            ofDrawBitmapString(p.cachedLines[i].text, gutterW / scale, 0);
            ofPopMatrix();
        }

        ofNoFill();
        ofSetLineWidth(isActive ? 2.5f * uiScale : 1.5f * uiScale);
        ofSetColor(isActive ? th.activeBorder : th.inactiveBorder);
        ofDrawRectRounded(p.box, 8.0f * uiScale);
        ofSetLineWidth(1.0f);
        ofFill();
    }

    void drawExportModal(const EditorTheme& th) {
        ofSetColor(0, 0, 0, 175);
        ofDrawRectangle(0, 0, ofGetWidth(), ofGetHeight());

        ofSetColor(th.paneBg);
        ofDrawRectRounded(modalBox, 12.0f * uiScale);
        ofNoFill();
        ofSetLineWidth(2.5f * uiScale);
        ofSetColor(th.activeBorder);
        ofDrawRectRounded(modalBox, 12.0f * uiScale);
        ofSetLineWidth(1.0f);
        ofFill();

        drawText("Save / Export As (Type Any Name)", modalBox.x + 16.0f * uiScale, modalBox.y + 34.0f * uiScale, 1.5f * uiScale, th.textColor);
        drawText("e.g. main.cpp, index.html, data.json, notes.md", modalBox.x + 16.0f * uiScale, modalBox.y + 58.0f * uiScale, 1.2f * uiScale, th.lineNumColor);

        ofSetColor(th.appBg);
        ofDrawRectRounded(modalInputBox, 8.0f * uiScale);
        ofNoFill();
        ofSetColor(th.activeBorder);
        ofDrawRectRounded(modalInputBox, 8.0f * uiScale);
        ofFill();

        string cursor = (static_cast<int>(ofGetElapsedTimef() * 2.0f) % 2 == 0) ? "|" : "";
        drawText(exportNameInput + cursor, modalInputBox.x + 12.0f * uiScale, modalInputBox.y + modalInputBox.height * 0.5f + 7.0f * uiScale, 1.65f * uiScale, th.textColor);

        drawButton(modalCancelBtn, "Cancel", th, false);
        drawButton(modalConfirmBtn, "Export", th, true);
    }
    string settingValue(int index) const {
        switch (index) {
            case 0: return smartFormatExport ? "On (HTML/JSON/CSV)" : "Raw Text Only";
            case 1: return themeIndex == 0 ? "High contrast" : themes[themeIndex].name;
            case 2: return splitView ? "On" : "Off";
            case 3: return syntaxHighlighting ? "On" : "Off";
            case 4: return lineNumbers ? "On" : "Off";
            case 5: return wordWrap ? "On" : "Off";
            case 6: return autoIndent ? "On" : "Off";
            case 7: return useTabs ? "Tabs" : "Spaces";
            case 8: return ofToString(fontScale) + "%";
            case 9: return ofToString(indentSpaces) + " spaces";
            case 10: return "Undo";
            case 11: return "Redo";
            case 12: return "Swap";
            case 13: return "Copy";
            case 14: return "Paste";
            default: return "";
        }
    }

    void drawSettings(const EditorTheme& th) {
        static const string labels[] = {
            "Smart HTML/JSON/CSV", "Color theme", "Split view", "Syntax colors",
            "Line numbers", "Wrap long lines", "Auto-indent", "Indent style",
            "Editor text size", "Indent width", "Undo last edit", "Redo edit",
            "Swap notes", "Copy active note", "Paste clipboard"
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

            drawText(labels[i], row.x + 12.0f * uiScale, row.y + row.height * 0.5f + 6.0f * uiScale, 1.4f * uiScale, th.textColor);
            if (i == 8 || i == 9) {
                drawText(settingValue(i), row.x + row.width - 178.0f * uiScale,
                         row.y + row.height * 0.5f + 6.0f * uiScale, 1.4f * uiScale, th.lineNumColor);
                drawButton(settingMinusButtons[i], "-", th);
                drawButton(settingPlusButtons[i], "+", th, true);
            } else {
                string value = settingValue(i);
                float textX = row.x + row.width - (value.size() * 8.0f * 1.4f * uiScale) - 16.0f * uiScale;
                drawText(value, std::max(row.x + row.width * 0.52f, textX),
                         row.y + row.height * 0.5f + 6.0f * uiScale, 1.4f * uiScale, th.activeBorder);
            }
        }
    }

    void draw() override {
        const EditorTheme& th = themes[ofClamp(themeIndex, 0, static_cast<int>(themes.size()) - 1)];
        ofBackground(th.appBg);
        if (settingsOpen) { drawSettings(th); return; }
        drawHeader(th, false);
        if (splitView) { drawPane(0, th); drawPane(1, th); }
        else drawPane(activePane, th);

        ofSetColor(th.headerBg);
        ofDrawRectangle(0, ofGetHeight() - 76.0f * uiScale, ofGetWidth(), 76.0f * uiScale);
        drawButton(footerButtons[0], "Notes", th);
        drawButton(footerButtons[1], "Export As", th);
        drawButton(footerButtons[2], "Options", th);
        drawButton(footerButtons[3], "Save", th, true);

        if (exportModalOpen) drawExportModal(th);
    }

    void activateSetting(int index, int x, int y) {
        switch (index) {
            case 0: smartFormatExport = !smartFormatExport; break;
            case 1: themeIndex = (themeIndex + 1) % static_cast<int>(themes.size()); break;
            case 2: splitView = !splitView; break;
            case 3: syntaxHighlighting = !syntaxHighlighting; break;
            case 4: lineNumbers = !lineNumbers; break;
            case 5: wordWrap = !wordWrap; break;
            case 6: autoIndent = !autoIndent; break;
            case 7: useTabs = !useTabs; break;
            case 8:
                if (settingMinusButtons[index].inside(x, y)) fontScale = std::max(100, fontScale - 15);
                else fontScale = std::min(300, fontScale + 15);
                break;
            case 9:
                if (settingMinusButtons[index].inside(x, y)) indentSpaces = std::max(1, indentSpaces - 1);
                else indentSpaces = std::min(8, indentSpaces + 1);
                break;
            case 10: undoEdit(); break;
            case 11: redoEdit(); break;
            case 12: swapHalves(); break;
            case 13: mirrorActiveToOther(); break;
            case 14: pasteClipboard(); break;
            default: break;
        }
        layoutUI();
    }
    void keyPressed(int key) override {
        if (exportModalOpen) {
            if (key == OF_KEY_ESC) { exportModalOpen = false; return; }
            if (key == OF_KEY_RETURN) { executeCustomExport(); return; }
            if (key == OF_KEY_BACKSPACE || key == OF_KEY_DEL) {
                if (!exportNameInput.empty()) exportNameInput.pop_back();
                return;
            }
            if (key == 22) { pasteClipboard(); return; }
            if (key >= 32 && key <= 126) exportNameInput += static_cast<char>(key);
            return;
        }

        if (key == OF_KEY_F1) { settingsOpen = !settingsOpen; return; }
        if (key == OF_KEY_ESC && settingsOpen) { settingsOpen = false; return; }
        if (key == OF_KEY_F2) { activePane = 1 - activePane; layoutUI(); return; }
        if (key == OF_KEY_F3) { splitView = !splitView; layoutUI(); return; }
        if (key == OF_KEY_F4 || key == 5) { openExportModal(); return; }

        if (settingsOpen) {
            if (key == OF_KEY_UP || key == OF_KEY_DOWN || key == OF_KEY_TAB) {
                int dir = key == OF_KEY_UP ? -1 : 1;
                focusedSetting = (focusedSetting + dir + 15) % 15;
                layoutUI();
            } else if (key == OF_KEY_RETURN || key == ' ') {
                const ofRectangle& plus = settingPlusButtons[focusedSetting];
                activateSetting(focusedSetting, static_cast<int>(plus.x + 1), static_cast<int>(plus.y + 1));
            }
            return;
        }

        if (key == OF_KEY_BACKSPACE) deleteBeforeCursor();
        else if (key == OF_KEY_DEL) deleteAfterCursor();
        else if (key == OF_KEY_LEFT) moveCursorHorizontal(-1);
        else if (key == OF_KEY_RIGHT) moveCursorHorizontal(1);
        else if (key == OF_KEY_UP) moveCursorVertical(-1);
        else if (key == OF_KEY_DOWN) moveCursorVertical(1);
        else if (key == OF_KEY_RETURN) handleNewline();
        else if (key == OF_KEY_TAB) insertIndent();
        else if (key == 26) undoEdit();
        else if (key == 25) redoEdit();
        else if (key == 22) pasteClipboard();
        else if (key >= 32 && key <= 126) handleSmartChar(static_cast<char>(key));
    }

    void mouseScrolled(int x, int y, float sx, float sy) override {
        if (exportModalOpen) return;
        if (settingsOpen && settingsViewport.inside(x, y)) {
            settingsScrollY -= sy * 48.0f * uiScale;
            layoutUI();
            return;
        }
        for (int i = 0; i < 2; ++i)
            if (panes[i].box.inside(x, y)) panes[i].scrollY -= sy * 32.0f * uiScale;
    }

    void placeCursorFromTap(int idx, int x, int y) {
        EditorPane& p = panes[idx];
        if (p.cachedLines.empty()) { p.cursorPos = p.buffer.size(); return; }
        float scale = fontScale / 100.0f;
        float charW = 8.0f * scale;
        float lineH = 20.0f * scale;
        float headerH = 44.0f * uiScale;
        float gutterW = lineNumbers ? 46.0f * scale : 12.0f * scale;

        float relY = y - (p.box.y + headerH + 8.0f * uiScale) + p.scrollY;
        int lineIdx = ofClamp(static_cast<int>(relY / lineH), 0, static_cast<int>(p.cachedLines.size()) - 1);
        float relX = x - (p.box.x + 10.0f * uiScale + gutterW);
        int col = std::max(0, static_cast<int>(std::round(relX / charW)));
        size_t maxLen = p.cachedLines[lineIdx].endIndex - p.cachedLines[lineIdx].startIndex;
        p.cursorPos = p.cachedLines[lineIdx].startIndex + std::min<size_t>(col, maxLen);
    }

    void mousePressed(int x, int y, int btn) override {
        if (exportModalOpen) {
            if (modalCancelBtn.inside(x, y)) { exportModalOpen = false; return; }
            if (modalConfirmBtn.inside(x, y)) { executeCustomExport(); return; }
            if (modalInputBox.inside(x, y)) { triggerAndroidKeyboard(); return; }
            return;
        }
        if (settingsOpen) {
            if (settingsDoneButton.inside(x, y)) { settingsOpen = false; draggingSettings = false; return; }
            if (settingsViewport.inside(x, y)) { draggingSettings = true; settingsDidScroll = false; lastSettingsTouchY = y; }
            return;
        }
        if (newNoteButton.inside(x, y)) { createNewFileInActive(); return; }
        if (footerButtons[0].inside(x, y)) { cycleNextFileInActive(); return; }
        if (footerButtons[1].inside(x, y)) { openExportModal(); return; }
        if (footerButtons[2].inside(x, y)) { settingsOpen = true; settingsScrollY = 0.0f; layoutUI(); return; }
        if (footerButtons[3].inside(x, y)) { saveAllPanes(); return; }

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
        if (exportModalOpen) return;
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
        if (exportModalOpen) return;
        if (settingsOpen && draggingSettings) {
            if (!settingsDidScroll) {
                for (int i = 0; i < static_cast<int>(settingRows.size()); ++i) {
                    if (settingRows[i].inside(x, y)) { focusedSetting = i; activateSetting(i, x, y); break; }
                }
            }
            draggingSettings = false;
            settingsDidScroll = false;
            return;
        }
        for (int i = 0; i < 2; ++i) {
            if (panes[i].isDragging && !panes[i].didDragMove && panes[i].box.inside(x, y)) {
                placeCursorFromTap(i, x, y);
                triggerAndroidKeyboard();
            }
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
void ofAndroidActivityInit() { main(0, nullptr); }

extern "C" JNIEXPORT void JNICALL Java_cc_openframeworks_OFAndroid_init(JNIEnv*, jclass) { ofAndroidApplicationInit(); }
extern "C" JNIEXPORT void JNICALL Java_cc_openframeworks_OFAndroid_onCreate(JNIEnv*, jclass) { ofAndroidActivityInit(); }
#else
int main() {
    ofGLFWWindowSettings settings;
    settings.setGLVersion(2, 1);
    settings.setSize(1280, 800);
    settings.windowMode = OF_WINDOW;
    auto window = ofCreateWindow(settings);
    ofRunApp(window, make_shared<ofApp>());
    ofRunMainLoop();
    return 0;
}
#endif
