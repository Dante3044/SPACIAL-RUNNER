#include "PluginEditor.h"

using namespace sr;

SpacialRunnerEditor::SpacialRunnerEditor(SpacialRunnerProcessor& p)
    : AudioProcessorEditor(&p), proc(p), masterKnob(p, "master", ""), sub(p), draw(p), rackView(p), matrix(p), global(p),
      filter(p), mods(p), strip(p), keyboard(p), monoButton(p, "mono", "MONO"), legatoButton(p, "legato", "LEGATO"),
      glideKnob(p, "glide", "GLIDE")
{
    setLookAndFeel(&lnf);
    addAndMakeVisible(canvas);
    canvas.painter = [this](juce::Graphics& g) { paintCanvas(g); };

    for (int i = 0; i < numOsc; ++i)
    {
        oscs[(size_t) i] = std::make_unique<OscPanel>(p, i);
        canvas.addAndMakeVisible(*oscs[(size_t) i]);
    }
    for (juce::Component* c : std::initializer_list<juce::Component*> { &presetBox, &prevButton, &nextButton, &browseButton,
             &saveButton, &masterKnob, &stats, &sub, &draw, &filter, &mods, &strip, &keyboard, &monoButton, &polyButton,
             &legatoButton, &glideKnob, &pitchWheel, &modWheel })
        canvas.addAndMakeVisible(c);
    canvas.addChildComponent(rackView);
    canvas.addChildComponent(matrix);
    canvas.addChildComponent(global);
    canvas.addChildComponent(warning);

    const char* names[] { "OSC", "DRAW / BRUSH", "FX RACK", "MATRIX", "GLOBAL" };
    for (int i = 0; i < 5; ++i)
    {
        tabs[(size_t) i].setButtonText(names[i]);
        tabs[(size_t) i].onClick = [this, i] { setTab(i); };
        canvas.addAndMakeVisible(tabs[(size_t) i]);
    }
    strip.onOpen = [this] { setTab(2); };
    presetBox.onClick = [this] { showPresetMenu(); };
    browseButton.onClick = [this] { showPresetMenu(); };
    prevButton.onClick = [this] { proc.presets.step(-1); reloadViews(); };
    nextButton.onClick = [this] { proc.presets.step(1); reloadViews(); };
    saveButton.onClick = [this] { showSaveDialog(); };
    polyButton.onClick = [this] { proc.setValue("mono", 0.f); };

    for (auto* s : { &pitchWheel, &modWheel })
    {
        s->setSliderStyle(juce::Slider::LinearVertical);
        s->setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    }
    pitchWheel.setRange(0, 16383, 1);
    pitchWheel.setValue(8192, juce::dontSendNotification);
    pitchWheel.onValueChange = [this]
    {
        const int v = (int) pitchWheel.getValue();
        proc.uiController(0xe0, v & 127, v >> 7);
    };
    pitchWheel.onDragEnd = [this] { pitchWheel.setValue(8192); };
    modWheel.setRange(0, 127, 1);
    modWheel.onValueChange = [this] { proc.uiController(0xb0, 1, (int) modWheel.getValue()); };

    warning.setColour(juce::Label::backgroundColourId, juce::Colour(0xee5a2045));
    warning.setJustificationType(juce::Justification::centred);
    warning.addMouseListener(this, false);
    stats.setFont(juce::FontOptions(12.f));

    // Coordenadas de diseno 1280 x 800
    canvas.setSize(1280, 800);
    presetBox.setBounds(484, 24, 220, 26);
    prevButton.setBounds(706, 24, 24, 26);
    nextButton.setBounds(732, 24, 24, 26);
    browseButton.setBounds(758, 24, 30, 26);
    saveButton.setBounds(790, 24, 46, 26);
    const int tabX[] { 846, 890, 996, 1066, 1130 }, tabW[] { 44, 106, 70, 64, 68 };
    for (int i = 0; i < 5; ++i) tabs[(size_t) i].setBounds(tabX[i], 22, tabW[i], 30);
    masterKnob.setBounds(1200, 8, 46, 60);
    stats.setBounds(1244, 18, 36, 40);
    stats.setBorderSize({});
    stats.setMinimumHorizontalScale(0.5f);
    warning.setBounds(240, 74, 800, 24);
    filter.setBounds(18, 398, 340, 206);
    mods.setBounds(370, 398, 892, 206);
    strip.setBounds(18, 614, 1244, 84);
    pitchWheel.setBounds(20, 712, 28, 80);
    modWheel.setBounds(56, 712, 28, 80);
    keyboard.setBounds(100, 706, 1040, 90);
    monoButton.setBounds(1152, 710, 62, 24);
    polyButton.setBounds(1216, 710, 50, 24);
    glideKnob.setBounds(1154, 738, 52, 58);
    legatoButton.setBounds(1204, 752, 76, 24);

    setTab(0);
    setResizable(true, true);
    setResizeLimits(960, 600, 1920, 1200);
    getConstrainer()->setFixedAspectRatio(1.6);
    setSize(1280, 800);
    startTimerHz(24);
}

SpacialRunnerEditor::~SpacialRunnerEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void SpacialRunnerEditor::paint(juce::Graphics& g) { g.fillAll(col::bg); }

void SpacialRunnerEditor::resized()
{
    canvas.setTransform(juce::AffineTransform::scale((float) getWidth() / 1280.f));
}

void SpacialRunnerEditor::paintCanvas(juce::Graphics& g)
{
    g.setGradientFill({ juce::Colour(0xff2b2340), 0.f, 0.f, col::bg.darker(0.3f), 0.f, 800.f, false });
    g.fillAll();
    g.setColour(col::line);
    g.drawHorizontalLine(72, 0.f, 1280.f);

    juce::Path logo;
    for (float x : { 20.f, 36.f })
    {
        logo.startNewSubPath(x, 22.f); logo.lineTo(x + 18.f, 52.f);
        logo.startNewSubPath(x + 18.f, 22.f); logo.lineTo(x, 52.f);
    }
    g.setColour(col::text);
    g.strokePath(logo, juce::PathStrokeType(4.f));
    g.setFont(juce::FontOptions(16.f, juce::Font::bold));
    g.drawText("AUDIO RX", 66, 18, 90, 18, juce::Justification::centredLeft);
    g.drawText("LABS", 66, 34, 90, 18, juce::Justification::centredLeft);
    g.setFont(juce::FontOptions(10.f));
    g.drawText("DASTMAN", 66, 52, 90, 12, juce::Justification::centredLeft);
    g.drawVerticalLine(158, 18.f, 56.f);

    g.setFont(juce::FontOptions(30.f, juce::Font::bold));
    g.setColour(col::accent.withAlpha(0.3f));
    g.drawText("SPACIAL RUNNER", 172, 20, 310, 36, juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xffd6c2ff));
    g.drawText("SPACIAL RUNNER", 171, 19, 310, 36, juce::Justification::centredLeft);
}

void SpacialRunnerEditor::setTab(int t)
{
    currentTab = t;
    for (int i = 0; i < 5; ++i) tabs[(size_t) i].setToggleState(i == t, juce::dontSendNotification);
    sub.setVisible(t == 0);
    sub.setBounds(18, 88, 66, 298);
    for (int i = 0; i < numOsc; ++i)
    {
        oscs[(size_t) i]->setVisible(t == 0);
        oscs[(size_t) i]->setBounds(94 + i * 242, 88, 232, 298);
    }
    draw.setVisible(t == 0 || t == 1);
    draw.setBounds(t == 0 ? juce::Rectangle<int>(822, 88, 440, 298) : juce::Rectangle<int>(18, 88, 1244, 298));
    draw.pull();
    rackView.setVisible(t == 2);
    matrix.setVisible(t == 3);
    global.setVisible(t == 4);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &rackView, &matrix, &global })
        c->setBounds(18, 88, 1244, 298);
    rackView.refresh();
}

void SpacialRunnerEditor::reloadViews()
{
    draw.pull();
    mods.reload();
}

static void refreshKnobs(juce::Component& c)
{
    if (! c.isVisible()) return;
    if (auto* s = dynamic_cast<ModSlider*>(&c)) s->refresh();
    for (auto* child : c.getChildren()) refreshKnobs(*child);
}

void SpacialRunnerEditor::timerCallback()
{
    rackView.refresh();
    refreshKnobs(canvas);
    presetBox.setButtonText("PRESET: " + proc.getPresetName());
    polyButton.setToggleState(proc.getValue("mono") < .5f, juce::dontSendNotification);
    stats.setText("POLY:\n" + juce::String(proc.getActiveVoices()) + "/" + juce::String((int) proc.getValue("voices"))
                  + "\nCPU:" + juce::String(juce::roundToInt(proc.cpuLoad.load() * 100.f)) + "%", juce::dontSendNotification);

    const auto message = proc.getWarning();
    warning.setVisible(message.isNotEmpty());
    if (message.isNotEmpty()) { warning.setText(message + "   (clic para cerrar)", juce::dontSendNotification); warning.toFront(false); }

    for (auto& o : oscs) if (o->isVisible()) o->refresh();
    mods.refresh();
    filter.repaint();
    strip.repaint();
    keyboard.repaint();

    // Recarga de curvas si el host restaura el estado
    const auto m = proc.getModel();
    juce::String key = m.presetName;
    for (auto& c : m.lfo) key << curveToString(c);
    if (key != lastData && ! juce::ModifierKeys::getCurrentModifiers().isAnyMouseButtonDown())
    {
        lastData = key;
        reloadViews();
    }
    if (warning.isMouseButtonDown()) proc.clearWarning();
}

void SpacialRunnerEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    menu.addItem(1, PresetManager::initName);
    const auto files = proc.presets.getPresetFiles();
    const auto root = PresetManager::getFolder();
    std::map<juce::String, juce::PopupMenu> folders; // subcarpetas = categorias
    for (int i = 0; i < files.size(); ++i)
    {
        const auto f = files[i];
        const bool ticked = f == proc.presets.currentFile();
        if (f.getParentDirectory() == root) menu.addItem(100 + i, f.getFileNameWithoutExtension(), true, ticked);
        else folders[f.getParentDirectory().getRelativePathFrom(root)].addItem(100 + i, f.getFileNameWithoutExtension(), true, ticked);
    }
    for (auto& folder : folders) menu.addSubMenu(folder.first, folder.second);
    menu.addSeparator();
    menu.addItem(2, "Guardar como...");
    menu.addItem(3, "Borrar preset actual", proc.presets.currentFile().existsAsFile());
    menu.addItem(4, "Abrir carpeta de presets");

    juce::Component::SafePointer<SpacialRunnerEditor> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&presetBox), [safe, files](int r)
    {
        if (safe == nullptr || r == 0) return;
        if (r == 1) safe->proc.presets.loadInit();
        else if (r == 2) safe->showSaveDialog();
        else if (r == 3)
            juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon, "Borrar preset",
                "Enviar el preset actual a la papelera?", "Borrar", "Cancelar", safe.getComponent(),
                juce::ModalCallbackFunction::create([safe](int ok)
                {
                    if (ok != 0 && safe != nullptr) { safe->proc.presets.removeCurrent(); safe->reloadViews(); }
                }));
        else if (r == 4) PresetManager::getFolder().revealToUser();
        else if (r >= 100 && r - 100 < files.size()) safe->proc.presets.load(files[r - 100]);
        safe->reloadViews();
    });
}

void SpacialRunnerEditor::showSaveDialog()
{
    auto* dialog = new juce::AlertWindow("Save Preset", "Nombre (usa Categoria/Nombre para organizar)",
                                         juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor("name", proc.getPresetName() == PresetManager::initName ? "Mi Preset" : proc.getPresetName());
    dialog->addButton("Guardar", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancelar", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<SpacialRunnerEditor> safe(this);
    dialog->enterModalState(true, juce::ModalCallbackFunction::create([safe, dialog](int result)
    {
        if (result != 1 || safe == nullptr) return;
        const auto text = dialog->getTextEditorContents("name").trim();
        const auto category = juce::File::createLegalFileName(text.upToLastOccurrenceOf("/", false, false));
        const auto name = juce::File::createLegalFileName(text.fromLastOccurrenceOf("/", false, false));
        if (name.isEmpty()) return;
        auto folder = PresetManager::getFolder();
        if (text.containsChar('/') && category.isNotEmpty()) folder = folder.getChildFile(category);
        folder.createDirectory();
        const bool ok = safe->proc.presets.saveTo(folder.getChildFile(name + ".srpreset"));
        if (! ok)
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Error", "No se pudo guardar el preset.");
    }), true);
}