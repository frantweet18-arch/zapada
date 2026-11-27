#include "MainComponent.h"
#include "ZapadaLookAndFeel.h"
#include "engine/Diagnostics.h"

namespace zapada
{
static juce::File getAppDataFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Zapada");
}

MainComponent::MainComponent (te::Engine& e)
    : engine (e)
{
    // proyecto de trabajo (en la etapa 0 es uno solo; los proyectos con nombre vienen después)
    auto editFile = getAppDataFolder().getChildFile ("proyecto-actual.tracktionedit");
    editFile.getParentDirectory().createDirectory();

    edit = editFile.existsAsFile() ? te::loadEditFromFile (engine, editFile)
                                   : te::createEmptyEdit (engine, editFile);
    edit->editFileRetriever = [editFile] { return editFile; };
    edit->playInStopEnabled = true;

    instruments = std::make_unique<BuiltInInstruments> (engine);

    AudioSetup::apply (engine, latency);

    keyboards = std::make_unique<KeyboardManager> (engine, *edit, *instruments,
                                                   getAppDataFolder().getChildFile ("teclados.json"));
    keyboards->onChanged = [this] { rebuildCards(); };
    keyboards->onNewKeyboard = [this] (const KeyboardRecord& rec) { askInstrumentFor (rec.id, true); };

    title.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    audioStatus.setFont (juce::FontOptions (14.0f));
    audioStatus.setJustificationType (juce::Justification::centredRight);
    emptyHint.setFont (juce::FontOptions (20.0f));
    emptyHint.setJustificationType (juce::Justification::centred);
    emptyHint.setColour (juce::Label::textColourId, juce::Colours::grey);

    devicesBox.setMultiLine (true);
    devicesBox.setReadOnly (true);
    devicesBox.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::plain));

    for (auto* b : { &lowLatency, &normalLatency, &safeLatency })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (1);
        addAndMakeVisible (b);
    }

    normalLatency.setToggleState (true, juce::dontSendNotification);
    lowLatency.onClick    = [this] { setLatency (LatencyMode::low); };
    normalLatency.onClick = [this] { setLatency (LatencyMode::normal); };
    safeLatency.onClick   = [this] { setLatency (LatencyMode::safe); };

    addAndMakeVisible (title);
    addAndMakeVisible (audioStatus);
    addAndMakeVisible (emptyHint);
    addAndMakeVisible (devicesBox);

    rebuildCards();
    refreshStatus();
    startTimer (1500);
    setSize (900, 560);
}

MainComponent::~MainComponent()
{
    stopTimer();
    keyboards.reset();

    if (edit != nullptr)
        te::EditFileOperations (*edit).save (true, true, false);
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
}

void MainComponent::resized()
{
    auto r = getLocalBounds().reduced (16);

    auto top = r.removeFromTop (44);
    title.setBounds (top.removeFromLeft (200));
    audioStatus.setBounds (top);

    auto bar = r.removeFromTop (44).reduced (0, 4);
    bar.removeFromLeft (4);
    lowLatency.setBounds (bar.removeFromLeft (150));
    bar.removeFromLeft (6);
    normalLatency.setBounds (bar.removeFromLeft (110));
    bar.removeFromLeft (6);
    safeLatency.setBounds (bar.removeFromLeft (110));

    r.removeFromTop (8);
    devicesBox.setBounds (r.removeFromBottom (150));
    r.removeFromBottom (8);

    emptyHint.setBounds (r);

    const int cardW = 260, cardH = 130;
    int x = r.getX(), y = r.getY();

    for (auto* c : cards)
    {
        if (x + cardW > r.getRight())
        {
            x = r.getX();
            y += cardH;
        }

        c->setBounds (x, y, cardW, cardH);
        x += cardW;
    }
}

void MainComponent::rebuildCards()
{
    cards.clear();

    for (auto& k : keyboards->getConnected())
    {
        const auto* rec = keyboards->getRecord (k.recordId);

        if (rec == nullptr)
            continue;

        const auto* info = instruments->find (rec->instrumentId);
        auto* card = cards.add (new KeyboardCard (k.name, info != nullptr ? info->label : "Piano", rec->colourIndex));
        const auto id = k.recordId;
        card->onClick = [this, id] { askInstrumentFor (id, false); };
        addAndMakeVisible (card);
    }

    emptyHint.setVisible (cards.isEmpty());
    resized();
    repaint();
}

void MainComponent::askInstrumentFor (const juce::String& recordId, bool isNewKeyboard)
{
    const auto* rec = keyboards->getRecord (recordId);

    if (rec == nullptr)
        return;

    const auto text = isNewKeyboard ? "¿Qué querés tocar con " + rec->name + "?"
                                    : "Instrumento para " + rec->name;

    auto* alert = new juce::AlertWindow (isNewKeyboard ? "Teclado nuevo" : "Cambiar instrumento", text,
                                         juce::MessageBoxIconType::NoIcon);

    int i = 1;

    for (auto& inst : instruments->getAll())
        alert->addButton (inst.label, i++);

    alert->enterModalState (true,
        juce::ModalCallbackFunction::create ([this, recordId] (int result)
        {
            const auto& all = instruments->getAll();

            // si cierran la ventana sin elegir, queda el piano que ya se asignó
            if (result >= 1 && result <= (int) all.size())
                keyboards->setInstrument (recordId, all[(size_t) result - 1].id);
        }),
        true);
}

void MainComponent::setLatency (LatencyMode m)
{
    latency = m;
    AudioSetup::apply (engine, m);
    edit->restartPlayback();
    refreshStatus();
}

void MainComponent::refreshStatus()
{
    audioStatus.setText (AudioSetup::describeCurrentDevice (engine), juce::dontSendNotification);

    const auto text = describeDevices (engine);

    if (devicesBox.getText() != text)
        devicesBox.setText (text, false);
}
} // namespace zapada
