    void draw() override {
        const EditorTheme& th = themes[ofClamp(static_cast<int>(themeSlider), 0, 3)];
