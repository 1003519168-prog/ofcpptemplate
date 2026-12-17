#include "ofMain.h"
#include "ofxGui.h"
//amogus easteregg
#ifdef TARGET_ANDROID
#include "ofxAndroid.h"
#include <jni.h>
#endif

struct EditorTheme {
    string name;
    ofColor appBg;
    ofColor paneBg;
    ofColor headerBg;
    ofColor activeBorder;
    ofColor inactiveBorder;
    ofColor activeLineBg;
    ofColor lineNumColor;
    ofColor textColor;
    ofColor keywordColor;
    ofColor stringColor;
    ofColor commentColor;
};

struct EditorPane {
    string fileName = "notes.txt";
    int fileIndex = 0;
    string buffer;
    ofRectangle box;
    float scrollY = 0.0f;
    float maxScrollY = 0.0f;
    bool isDragging = false;
    bool didDragMove = false;
    float lastTouchY = 0.0f;
};

class ofApp : public ofBaseApp {
public:
    ofxPanel gui;
    ofxToggle showGuiToggle;
    ofxButton newFileBtn;
    ofxButton nextFileBtn;
    ofxButton saveBtn;
    ofxButton swapPanesBtn;
    ofxButton mirrorPaneBtn;
    ofxButton pasteBtn;
    ofxButton indentBtn;
    ofxButton keyboardBtn;

    ofxIntSlider themeSlider;
    ofxToggle syntaxToggle;
    ofxToggle splitHalfToggle;
    ofxToggle autoIndentToggle;
    ofxToggle useTabsToggle;
    ofxIntSlider indentSpacesSlider;
    ofxToggle wordWrapToggle;
    ofxToggle lineNumbersToggle;
    ofxIntSlider fontScaleSlider;

    EditorPane panes[2];
    int activePane = 0;

    vector<EditorTheme> themes;
    vector<string> fileList;
    string baseDir;
    string statusMessage;
    float statusTimer = 0.0f;

    void setup() override {
        ofSetFrameRate(60);
        initThemes();

        baseDir = ofToDataPath("", true);
        ofDirectory dir(baseDir);
        if (!dir.exists()) {
            dir.create(true);
        }

        setupGui();
        refreshFileList();

        if (fileList.empty()) {
            panes[0].fileName = "left_code.cpp";
            panes[0].buffer = "#include \"ofMain.h\"\n\n"
                              "// Left Half: Active C++ Buffer\n"
                              "void setup() {\n"
                              "    string msg = \"Split view + styling!\";\n"
                              "    ofLog() << msg;\n"
                              "}\n";
            savePane(0);

            panes[1].fileName = "right_notes.md";
            panes[1].buffer = "# Right Half: Notes & Reference\n\n"
                              "// Tap either half to focus it.\n"
                              "- Use 'Next File (Active)' to cycle files\n"
                              "- Use 'Swap Left <-> Right' to flip\n"
                              "- Slide 'Theme (0-3)' to restyle live\n";
            savePane(1);
            refreshFileList();
        } else {
            loadFileIntoPane(0, 0);
            loadFileIntoPane(1, fileList.size() > 1 ? 1 : 0);
        }

        layoutUI();
    }

    void initThemes() {
        themes = {
            {
                "Dracula",
                ofColor(24, 25, 34),
                ofColor(40, 42, 54),
                ofColor(52, 55, 70),
                ofColor(189, 147, 249),
                ofColor(68, 71, 90),
                ofColor(68, 71, 90, 110),
                ofColor(98, 114, 164),
                ofColor(248, 248, 242),
                ofColor(255, 121, 198),
                ofColor(241, 250, 140),
                ofColor(98, 114, 164)
            },
            {
                "Monokai",
                ofColor(28, 29, 24),
                ofColor(39, 40, 34),
                ofColor(54, 56, 48),
                ofColor(166, 226, 46),
                ofColor(73, 72, 62),
                ofColor(73, 72, 62, 120),
                ofColor(144, 144, 138),
                ofColor(248, 248, 242),
                ofColor(249, 38, 114),
                ofColor(230, 219, 116),
                ofColor(117, 113, 94)
            },
            {
                "Solarized Dark",
                ofColor(0, 33, 43),
                ofColor(0, 43, 54),
                ofColor(7, 54, 66),
                ofColor(42, 161, 152),
                ofColor(88, 110, 117),
                ofColor(7, 54, 66, 170),
                ofColor(88, 110, 117),
                ofColor(147, 161, 161),
                ofColor(133, 153, 0),
                ofColor(42, 161, 152),
                ofColor(101, 123, 131)
            },
            {
                "Cyber Nord",
                ofColor(36, 41, 51),
                ofColor(46, 52, 64),
                ofColor(59, 66, 82),
                ofColor(136, 192, 208),
                ofColor(76, 86, 106),
                ofColor(67, 76, 94, 150),
                ofColor(129, 161, 193),
                ofColor(236, 239, 244),
                ofColor(129, 161, 193),
                ofColor(163, 190, 140),
                ofColor(129, 161, 193)
            }
        };
    }

    void setupGui() {
        gui.setup("oF Split Studio");
        gui.setPosition(12, 12);
        gui.setWidthElements(250);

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
    }

    void layoutUI() {
        float w = ofGetWidth();
        float h = ofGetHeight();
        float pad = 12.0f;
        float gap = 10.0f;
        float statusBarH = 30.0f;

        float startX = pad;
        float startY = pad;

        if (showGuiToggle) {
            if (w > h * 1.1f) {
                startX = gui.getPosition().x + gui.getWidth() + pad;
            } else {
                startY = gui.getPosition().y + gui.getHeight() + pad;
            }
        } else {
            startY = pad + 34.0f;
        }

        float availW = std::max(200.0f, w - startX - pad);
        float availH = std::max(160.0f, h - startY - pad - statusBarH);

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
        for (size_t i = 0; i < dir.size(); i++) {
            if (dir.getFile(i).isFile()) {
                fileList.push_back(dir.getName(i));
            }
        }
    }

    void loadFileIntoPane(int paneIdx, int fileIdx) {
        if (fileList.empty()) return;
        int wrappedIdx = fileIdx % static_cast<int>(fileList.size());
        panes[paneIdx].fileIndex = wrappedIdx;
        panes[paneIdx].fileName = fileList[wrappedIdx];

        string fullPath = ofFilePath::join(baseDir, panes[paneIdx].fileName);
        if (ofFile::doesFileExist(fullPath)) {
            panes[paneIdx].buffer = ofBufferFromFile(fullPath).getText();
            panes[paneIdx].scrollY = 0.0f;
            setStatus("Pane " + string(paneIdx == 0 ? "LEFT" : "RIGHT") + " -> " + panes[paneIdx].fileName);
        }
    }

    void savePane(int paneIdx) {
        string fullPath = ofFilePath::join(baseDir, panes[paneIdx].fileName);
        ofBuffer buf(panes[paneIdx].buffer.data(), panes[paneIdx].buffer.size());
        ofBufferToFile(fullPath, buf, false);
    }

    void saveAllPanes() {
        savePane(0);
        savePane(1);
        setStatus("Saved both halves (" + panes[0].fileName + " & " + panes[1].fileName + ")");
    }

    void createNewFileInActive() {
        int num = 1;
        string candidate;
        while (true) {
            candidate = "note_" + ofToString(num) + ".txt";
            if (!ofFile::doesFileExist(ofFilePath::join(baseDir, candidate))) break;
            num++;
        }
        panes[activePane].fileName = candidate;
        panes[activePane].buffer = "// " + candidate + "\n";
        panes[activePane].scrollY = 0.0f;
        savePane(activePane);
        refreshFileList();
        setStatus("Created " + candidate + " in " + (activePane == 0 ? "LEFT" : "RIGHT") + " half");
    }

    void cycleNextFileInActive() {
        refreshFileList();
        if (fileList.empty()) return;
        loadFileIntoPane(activePane, panes[activePane].fileIndex + 1);
    }
    void swapHalves() {
        std::swap(panes[0].fileName, panes[1].fileName);
        std::swap(panes[0].fileIndex, panes[1].fileIndex);
        std::swap(panes[0].buffer, panes[1].buffer);
        std::swap(panes[0].scrollY, panes[1].scrollY);
        setStatus("Swapped Left <-> Right halves");
    }

    void mirrorActiveToOther() {
        int other = 1 - activePane;
        panes[other].buffer = panes[activePane].buffer;
        savePane(other);
        setStatus("Copied text to " + string(other == 0 ? "RIGHT" : "LEFT") + " half");
    }

    string getIndentUnit() const {
        return useTabsToggle ? "\t" : string(static_cast<size_t>(indentSpacesSlider), ' ');
    }

    void insertIndent() {
        panes[activePane].buffer += getIndentUnit();
    }

    void handleNewline() {
        string& buf = panes[activePane].buffer;
        if (!autoIndentToggle) {
            buf += '\n';
            return;
        }
        size_t lineStart = buf.find_last_of('\n');
        lineStart = (lineStart == string::npos) ? 0 : lineStart + 1;
        string currentLine = buf.substr(lineStart);

        string leading;
        for (char c : currentLine) {
            if (c == ' ' || c == '\t') leading += c;
            else break;
        }

        size_t lastNonSpace = currentLine.find_last_not_of(" \t\r");
        bool addExtra = false;
        if (lastNonSpace != string::npos) {
            char ch = currentLine[lastNonSpace];
            if (ch == '{' || ch == ':') addExtra = true;
        }

        buf += '\n' + leading + (addExtra ? getIndentUnit() : "");
    }

    void pasteClipboard() {
        string clip = ofGetWindowPtr()->getClipboardString();
        if (!clip.empty()) {
            panes[activePane].buffer += clip;
            setStatus("Pasted " + ofToString(clip.size()) + " chars");
        }
    }

    void triggerAndroidKeyboard() {
    void triggerAndroidKeyboard() {
#ifdef TARGET_ANDROID
        JNIEnv* env = ofxGetJNIEnv();
        jobject activity = ofxGetOFActivity();
        if (env && activity) {
            jclass activityClass = env->GetObjectClass(activity);
            jmethodID showKeyboard = env->GetMethodID(activityClass, "showSoftKeyboard", "()V");
            if (showKeyboard) {
                env->CallVoidMethod(activity, showKeyboard);
            }
        }
#endif
    }


    void setStatus(const string& msg) {
        statusMessage = msg;
        statusTimer = 4.0f;
    }

    ofColor getStyledLineColor(const string& line, const EditorTheme& th) const {
        if (!syntaxToggle) return th.textColor;

        size_t first = line.find_first_not_of(" \t");
        if (first == string::npos) return th.textColor;
        string trimmed = line.substr(first);

        if (trimmed.rfind("//", 0) == 0 || trimmed.rfind("/*", 0) == 0) return th.commentColor;
        if (trimmed.rfind("#", 0) == 0) return th.keywordColor;
        if (trimmed.find('"') != string::npos) return th.stringColor;

        static const vector<string> keywords = {
            "void ", "int ", "float ", "double ", "bool ", "string ",
            "class ", "struct ", "return", "if ", "else", "for ", "while "
        };
        for (const auto& kw : keywords) {
            if (trimmed.find(kw) != string::npos) return th.keywordColor;
        }
        return th.textColor;
    }

    void update() override {
        layoutUI();
        if (statusTimer > 0.0f) {
            statusTimer -= ofGetLastFrameTime();
        }
    }
    void drawPane(int idx, const EditorTheme& th) {
        EditorPane& p = panes[idx];
        if (p.box.width <= 0 || p.box.height <= 0) return;

        bool isActive = (idx == activePane);
        float scale = fontScaleSlider / 100.0f;
        float charW = 8.0f * scale;
        float lineH = 15.0f * scale;
        float headerH = 30.0f;
        int tabWidth = indentSpacesSlider;

        ofSetColor(th.paneBg);
        ofDrawRectRounded(p.box, 8.0f);

        ofSetColor(isActive ? th.activeBorder : th.headerBg);
        ofDrawRectRounded(p.box.x, p.box.y, p.box.width, headerH, 8.0f);

        ofSetColor(isActive ? th.appBg : th.textColor);
        string sideTag = (idx == 0) ? "[L] " : "[R] ";
        string title = sideTag + p.fileName + (isActive ? "  *ACTIVE*" : "");
        ofDrawBitmapString(title, p.box.x + 12.0f, p.box.y + 20.0f);

        string cursor = (isActive && (static_cast<int>(ofGetElapsedTimef() * 2.0f) % 2 == 0)) ? "_" : "";
        string display = p.buffer + cursor;

        float gutterW = lineNumbersToggle ? (40.0f * scale) : 10.0f;
        float textAreaW = p.box.width - gutterW - 22.0f;
        int maxCols = std::max(8, static_cast<int>(textAreaW / charW));

        vector<string> renderLines;
        vector<string> lineNums;
        vector<bool> isCursorLine;
        int logicalLine = 1;
        string currentLine;
        bool isFirstSubline = true;

        for (char c : display) {
            if (c == '\n') {
                renderLines.push_back(currentLine);
                lineNums.push_back(isFirstSubline ? ofToString(logicalLine) : "");
                isCursorLine.push_back(false);
                currentLine.clear();
                logicalLine++;
                isFirstSubline = true;
            } else if (c == '\t') {
                int spaces = tabWidth - (static_cast<int>(currentLine.size()) % tabWidth);
                for (int s = 0; s < spaces; s++) {
                    if (wordWrapToggle && static_cast<int>(currentLine.size()) >= maxCols) {
                        renderLines.push_back(currentLine);
                        lineNums.push_back(isFirstSubline ? ofToString(logicalLine) : "");
                        isCursorLine.push_back(false);
                        currentLine.clear();
                        isFirstSubline = false;
                    }
                    currentLine += ' ';
                }
            } else {
                if (wordWrapToggle && static_cast<int>(currentLine.size()) >= maxCols) {
                    renderLines.push_back(currentLine);
                    lineNums.push_back(isFirstSubline ? ofToString(logicalLine) : "");
                    isCursorLine.push_back(false);
                    currentLine.clear();
                    isFirstSubline = false;
                }
                currentLine += c;
            }
        }
        renderLines.push_back(currentLine);
        lineNums.push_back(isFirstSubline ? ofToString(logicalLine) : "");
        isCursorLine.push_back(isActive);

        float viewportH = p.box.height - headerH - 14.0f;
        float contentH = renderLines.size() * lineH;
        p.maxScrollY = std::max(0.0f, contentH - viewportH);
        p.scrollY = ofClamp(p.scrollY, 0.0f, p.maxScrollY);

        float startY = p.box.y + headerH + 18.0f - p.scrollY;
        float minY = p.box.y + headerH + 6.0f;
        float maxY = p.box.y + p.box.height - 6.0f;

        for (size_t i = 0; i < renderLines.size(); i++) {
            float y = startY + i * lineH;
            if (y < minY || y > maxY) continue;

            if (isCursorLine[i]) {
                ofSetColor(th.activeLineBg);
                ofDrawRectangle(p.box.x + 4.0f, y - (11.0f * scale), p.box.width - 8.0f, lineH);
            }

            ofPushMatrix();
            ofTranslate(p.box.x + 10.0f, y);
            ofScale(scale, scale);

            if (lineNumbersToggle && !lineNums[i].empty()) {
                ofSetColor(th.lineNumColor);
                ofDrawBitmapString(lineNums[i], 0, 0);
            }

            ofSetColor(getStyledLineColor(renderLines[i], th));
            ofDrawBitmapString(renderLines[i], gutterW / scale, 0);
            ofPopMatrix();
        }

        if (p.maxScrollY > 0.0f) {
            float trackH = p.box.height - headerH - 14.0f;
            float thumbH = std::max(22.0f, trackH * (viewportH / contentH));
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
        const EditorTheme& th = themes[ofClamp(themeSlider, 0, static_cast<int>(themes.size()) - 1)];
        ofBackground(th.appBg);

        if (splitHalfToggle) {
            drawPane(0, th);
            drawPane(1, th);
        } else {
            drawPane(activePane, th);
        }

        if (showGuiToggle) {
            gui.draw();
        } else {
            ofSetColor(th.headerBg);
            ofDrawRectRounded(12, 10, 175, 26, 6);
            ofSetColor(th.activeBorder);
            ofDrawBitmapString("[Show Controls (F1)]", 20, 27);
        }

        ofSetColor(statusTimer > 0.0f ? th.activeBorder : th.lineNumColor);
        string footer = "Theme: " + th.name + " | Active: " + (activePane == 0 ? "LEFT" : "RIGHT") + " | " + statusMessage;
        ofDrawBitmapString(footer, 12.0f, ofGetHeight() - 10.0f);
    }

    void keyPressed(int key) override {
        if (key == OF_KEY_F1) {
            showGuiToggle = !showGuiToggle;
            return;
        }
        if (key == OF_KEY_F2) {
            activePane = 1 - activePane;
            return;
        }

        string& buf = panes[activePane].buffer;
        if (key == OF_KEY_BACKSPACE || key == OF_KEY_DEL) {
            if (!buf.empty()) buf.pop_back();
        } else if (key == OF_KEY_RETURN) {
            handleNewline();
        } else if (key == OF_KEY_TAB) {
            insertIndent();
        } else if (key == OF_KEY_UP) {
            panes[activePane].scrollY -= 30.0f;
        } else if (key == OF_KEY_DOWN) {
            panes[activePane].scrollY += 30.0f;
        } else if (key >= 32 && key <= 126) {
            buf += static_cast<char>(key);
        }
    }

    void mouseScrolled(int x, int y, float scrollX, float scrollYDelta) override {
        for (int i = 0; i < 2; i++) {
            if (panes[i].box.inside(x, y)) {
                panes[i].scrollY -= scrollYDelta * 28.0f;
            }
        }
    }

    void mousePressed(int x, int y, int button) override {
        if (!showGuiToggle && ofRectangle(12, 10, 175, 26).inside(x, y)) {
            showGuiToggle = true;
            return;
        }

        for (int i = 0; i < 2; i++) {
            if (panes[i].box.inside(x, y)) {
                activePane = i;
                panes[i].isDragging = true;
                panes[i].didDragMove = false;
                panes[i].lastTouchY = y;
                break;
            }
        }
    }

    void mouseDragged(int x, int y, int button) override {
        for (int i = 0; i < 2; i++) {
            if (panes[i].isDragging) {
                float dy = y - panes[i].lastTouchY;
                if (std::abs(dy) > 4.0f) panes[i].didDragMove = true;
                panes[i].scrollY -= dy;
                panes[i].lastTouchY = y;
            }
        }
    }

    void mouseReleased(int x, int y, int button) override {
        for (int i = 0; i < 2; i++) {
            if (panes[i].isDragging && !panes[i].didDragMove && panes[i].box.inside(x, y)) {
                triggerAndroidKeyboard();
            }
            panes[i].isDragging = false;
        }
    }

    void windowResized(int w, int h) override {
        layoutUI();
    }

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

int main() {
    ofSetupOpenGL(1280, 800, OF_WINDOW);
    ofRunApp(new ofApp());
    return 0;
}
