#include "ofMain.h"
#include "ofxGui.h"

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
    ofxPanel gui;
    ofxToggle showGuiToggle, syntaxToggle, splitHalfToggle;
    ofxToggle autoIndentToggle, useTabsToggle, wordWrapToggle, lineNumbersToggle;
    ofxButton newFileBtn, nextFileBtn, saveBtn, swapPanesBtn, mirrorPaneBtn, pasteBtn, indentBtn, keyboardBtn;
    ofxIntSlider themeSlider, indentSpacesSlider, fontScaleSlider;

    EditorPane panes[2];
    int activePane = 0;
    vector<EditorTheme> themes;
    vector<string> fileList;
    string baseDir, statusMessage;
    float statusTimer = 0.0f;

    void setup() override {
        ofSetFrameRate(60);
        themes = {
            {"Dracula", {24,25,34}, {40,42,54}, {52,55,70}, {189,147,249}, {68,71,90}, {68,71,90,110}, {98,114,164}, {248,248,242}, {255,121,198}, {241,250,140}, {98,114,164}},
            {"Monokai", {28,29,24}, {39,40,34}, {54,56,48}, {166,226,46}, {73,72,62}, {73,72,62,120}, {144,144,138}, {248,248,242}, {249,38,114}, {230,219,116}, {117,113,94}},
            {"Solarized", {0,33,43}, {0,43,54}, {7,54,66}, {42,161,152}, {88,110,117}, {7,54,66,170}, {88,110,117}, {147,161,161}, {133,153,0}, {42,161,152}, {101,123,131}},
            {"Cyber Nord", {36,41,51}, {46,52,64}, {59,66,82}, {136,192,208}, {76,86,106}, {67,76,94,150}, {129,161,193}, {236,239,244}, {129,161,193}, {163,190,140}, {129,161,193}}
        };

        baseDir = ofToDataPath("", true);
        ofDirectory dir(baseDir);
        if (!dir.exists()) dir.create(true);

        gui.setup("oF Split Studio");
        gui.setPosition(12, 12);
        gui.setWidthElements(245);

        newFileBtn.addListener(this, &ofApp::createNewFileInActive);
        nextFileBtn.addListener(this, &ofApp::cycleNextFileInActive);
        saveBtn.addListener(this, &ofApp::saveAllPanes);
        swapPanesBtn.addListener(this, &ofApp::swapHalves);
        mirrorPaneBtn.addListener(this, &ofApp::mirrorActiveToOther);
        pasteBtn.addListener(this, &ofApp::pasteClipboard);
        indentBtn.addListener(this, &ofApp::insertIndent);
        keyboardBtn.addListener(this, &ofApp::triggerAndroidKeyboard);

        gui.add(showGuiToggle.setup("Show Controls (F1)", true));
        gui.add(themeSlider.setup("Theme (0-3)", 0, 0, 3));
        gui.add(syntaxToggle.setup("Syntax Styling", true));
        gui.add(splitHalfToggle.setup("Split Halves (L/R)", true));
        gui.add(newFileBtn.setup("+ New File (Active)"));
        gui.add(nextFileBtn.setup("Next File (Active)"));
        gui.add(saveBtn.setup("Save Both Halves"));
        gui.add(swapPanesBtn.setup("Swap Left <-> Right"));
        gui.add(mirrorPaneBtn.setup("Copy Active -> Other"));
        gui.add(pasteBtn.setup("Paste Clipboard"));
        gui.add(indentBtn.setup("Insert Indent"));
        gui.add(keyboardBtn.setup("Toggle Keyboard"));
        gui.add(autoIndentToggle.setup("Auto-Indent", true));
        gui.add(useTabsToggle.setup("Use Tabs (\\t)", false));
        gui.add(indentSpacesSlider.setup("Indent Spaces", 4, 1, 8));
        gui.add(wordWrapToggle.setup("Word Wrap", true));
        gui.add(lineNumbersToggle.setup("Line Numbers", true));
        gui.add(fontScaleSlider.setup("Text Scale %", 100, 80, 180));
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
        float w = ofGetWidth(), h = ofGetHeight(), pad = 12.0f, gap = 10.0f;
        float startX = pad, startY = pad;
        if (showGuiToggle) {
            if (w > h * 1.1f) startX = gui.getPosition().x + gui.getWidth() + pad;
            else startY = gui.getPosition().y + gui.getHeight() + pad;
        } else {
            startY = pad + 34.0f;
        }
        float availW = std::max(200.0f, w - startX - pad);
        float availH = std::max(160.0f, h - startY - pad - 30.0f);
        if (splitHalfToggle) {
            float halfW = (availW - gap) * 0.5f;
            panes[0].box.set(startX, startY, halfW, availH);
            panes[1].box.set(startX + halfW + gap, startY, halfW, availH);
        } else {
            panes[activePane].box.set(startX, startY, availW, availH);
            panes[1 - activePane].box.set(0, 0, 0, 0);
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
        return useTabsToggle ? "\t" : string(static_cast<size_t>(indentSpacesSlider), ' ');
    }

    void insertIndent() { panes[activePane].buffer += getIndentUnit(); }

    void handleNewline() {
        string& buf = panes[activePane].buffer;
        if (!autoIndentToggle) { buf += '\n'; return; }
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
        if (!syntaxToggle) return th.textColor;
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

    void drawPane(int idx, const EditorTheme& th) {
        EditorPane& p = panes[idx];
        if (p.box.width <= 0 || p.box.height <= 0) return;
        bool isActive = (idx == activePane);
        float scale = fontScaleSlider / 100.0f, charW = 8.0f * scale, lineH = 15.0f * scale, headerH = 30.0f;
        int tabW = indentSpacesSlider;

        ofSetColor(th.paneBg);
        ofDrawRectRounded(p.box, 8.0f);
        ofSetColor(isActive ? th.activeBorder : th.headerBg);
        ofDrawRectRounded(p.box.x, p.box.y, p.box.width, headerH, 8.0f);
        ofSetColor(isActive ? th.appBg : th.textColor);
        ofDrawBitmapString((idx == 0 ? "[L] " : "[R] ") + p.fileName + (isActive ? " *ACTIVE*" : ""), p.box.x + 12.0f, p.box.y + 20.0f);

        string cursor = (isActive && (static_cast<int>(ofGetElapsedTimef() * 2.0f) % 2 == 0)) ? "_" : "";
        string display = p.buffer + cursor;
        float gutterW = lineNumbersToggle ? (40.0f * scale) : 10.0f;
        int maxCols = std::max(8, static_cast<int>((p.box.width - gutterW - 22.0f) / charW));

        vector<string> lines, nums;
        vector<bool> cursorLine;
        int ln = 1;
        string cur;
        bool firstSub = true;

        for (char c : display) {
            if (c == '\n') {
                lines.push_back(cur); nums.push_back(firstSub ? ofToString(ln) : ""); cursorLine.push_back(false);
                cur.clear(); ln++; firstSub = true;
            } else if (c == '\t') {
                int sp = tabW - (static_cast<int>(cur.size()) % tabW);
                for (int s = 0; s < sp; s++) {
                    if (wordWrapToggle && static_cast<int>(cur.size()) >= maxCols) {
                        lines.push_back(cur); nums.push_back(firstSub ? ofToString(ln) : ""); cursorLine.push_back(false);
                        cur.clear(); firstSub = false;
                    }
                    cur += ' ';
                }
            } else {
                if (wordWrapToggle && static_cast<int>(cur.size()) >= maxCols) {
                    lines.push_back(cur); nums.push_back(firstSub ? ofToString(ln) : ""); cursorLine.push_back(false);
                    cur.clear(); firstSub = false;
                }
                cur += c;
            }
        }
        lines.push_back(cur); nums.push_back(firstSub ? ofToString(ln) : ""); cursorLine.push_back(isActive);

        float viewH = p.box.height - headerH - 14.0f, contentH = lines.size() * lineH;
        p.maxScrollY = std::max(0.0f, contentH - viewH);
        p.scrollY = ofClamp(p.scrollY, 0.0f, p.maxScrollY);

        float startY = p.box.y + headerH + 18.0f - p.scrollY;
        for (size_t i = 0; i < lines.size(); i++) {
            float y = startY + i * lineH;
            if (y < p.box.y + headerH + 6.0f || y > p.box.y + p.box.height - 6.0f) continue;
            if (cursorLine[i]) {
                ofSetColor(th.activeLineBg);
                ofDrawRectangle(p.box.x + 4.0f, y - (11.0f * scale), p.box.width - 8.0f, lineH);
            }
            ofPushMatrix();
            ofTranslate(p.box.x + 10.0f, y);
            ofScale(scale, scale);
            if (lineNumbersToggle && !nums[i].empty()) {
                ofSetColor(th.lineNumColor);
                ofDrawBitmapString(nums[i], 0, 0);
            }
            ofSetColor(getStyledLineColor(lines[i], th));
            ofDrawBitmapString(lines[i], gutterW / scale, 0);
            ofPopMatrix();
        }

        if (p.maxScrollY > 0.0f) {
            float trackH = p.box.height - headerH - 14.0f;
            float thumbH = std::max(22.0f, trackH * (viewH / contentH));
            float thumbY = p.box.y + headerH + 7.0f + (p.scrollY / p.maxScrollY) * (trackH - thumbH);
            ofSetColor(th.lineNumColor);
            ofDrawRectRounded(p.box.getRight() - 7.0f, thumbY, 4.0f, thumbH, 2.0f);
        }

        ofNoFill();
        ofSetLineWidth(isActive ? 2.5f : 1.0f);
        ofSetColor(isActive ? th.activeBorder : th.inactiveBorder);
        ofDrawRectRounded(p.box, 8.0f);
        ofSetLineWidth(1.0f);
        ofFill();
    }

    void draw() override {
        const EditorTheme& th = themes[ofClamp(static_cast<int>(themeSlider), 0, 3)];

        ofBackground(th.appBg);
        if (splitHalfToggle) { drawPane(0, th); drawPane(1, th); }
        else drawPane(activePane, th);

        if (showGuiToggle) gui.draw();
        else {
            ofSetColor(th.headerBg); ofDrawRectRounded(12, 10, 175, 26, 6);
            ofSetColor(th.activeBorder); ofDrawBitmapString("[Show Controls (F1)]", 20, 27);
        }
        ofSetColor(statusTimer > 0.0f ? th.activeBorder : th.lineNumColor);
        ofDrawBitmapString("Theme: " + th.name + " | Active: " + (activePane == 0 ? "LEFT" : "RIGHT") + " | " + statusMessage, 12.0f, ofGetHeight() - 10.0f);
    }

    void keyPressed(int key) override {
        if (key == OF_KEY_F1) { showGuiToggle = !showGuiToggle; return; }
        if (key == OF_KEY_F2) { activePane = 1 - activePane; return; }
        string& buf = panes[activePane].buffer;
        if (key == OF_KEY_BACKSPACE || key == OF_KEY_DEL) { if (!buf.empty()) buf.pop_back(); }
        else if (key == OF_KEY_RETURN) handleNewline();
        else if (key == OF_KEY_TAB) insertIndent();
        else if (key == OF_KEY_UP) panes[activePane].scrollY -= 30.0f;
        else if (key == OF_KEY_DOWN) panes[activePane].scrollY += 30.0f;
        else if (key >= 32 && key <= 126) buf += static_cast<char>(key);
    }

    void mouseScrolled(int x, int y, float sx, float sy) override {
        for (int i = 0; i < 2; i++) if (panes[i].box.inside(x, y)) panes[i].scrollY -= sy * 28.0f;
    }

    void mousePressed(int x, int y, int btn) override {
        if (!showGuiToggle && ofRectangle(12, 10, 175, 26).inside(x, y)) { showGuiToggle = true; return; }
        for (int i = 0; i < 2; i++) {
            if (panes[i].box.inside(x, y)) {
                activePane = i; panes[i].isDragging = true; panes[i].didDragMove = false; panes[i].lastTouchY = y; break;
            }
        }
    }

    void mouseDragged(int x, int y, int btn) override {
        for (int i = 0; i < 2; i++) {
            if (panes[i].isDragging) {
                float dy = y - panes[i].lastTouchY;
                if (std::abs(dy) > 4.0f) panes[i].didDragMove = true;
                panes[i].scrollY -= dy; panes[i].lastTouchY = y;
            }
        }
    }

    void mouseReleased(int x, int y, int btn) override {
        for (int i = 0; i < 2; i++) {
            if (panes[i].isDragging && !panes[i].didDragMove && panes[i].box.inside(x, y)) triggerAndroidKeyboard();
            panes[i].isDragging = false;
        }
    }

    void windowResized(int w, int h) override { layoutUI(); }

    void exit() override {
        newFileBtn.removeListener(this, &ofApp::createNewFileInActive);
        nextFileBtn.removeListener(this, &ofApp::cycleNextFileInActive);
        saveBtn.removeListener(this, &ofApp::saveAllPanes);
        swapPanesBtn.removeListener(this, &ofApp::swapHalves);
        mirrorPaneBtn.removeListener(this, &ofApp::mirrorActiveToOther);
        pasteBtn.removeListener(this, &ofApp::pasteClipboard);
        indentBtn.removeListener(this, &ofApp::insertIndent);
        keyboardBtn.removeListener(this, &ofApp::triggerAndroidKeyboard);
    }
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
