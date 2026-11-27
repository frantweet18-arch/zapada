#include "ui/MainComponent.h"
#include "ui/ZapadaLookAndFeel.h"

namespace zapada
{
class MainWindow : public juce::DocumentWindow
{
public:
    explicit MainWindow (te::Engine& engine)
        : DocumentWindow ("Zapada", juce::Colour (0xff15171c), DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new MainComponent (engine), true);
        setResizable (true, true);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }
};

class ZapadaApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return "Zapada"; }
    const juce::String getApplicationVersion() override { return ZAPADA_VERSION; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void initialise (const juce::String&) override
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        engine = std::make_unique<te::Engine> ("Zapada");
        window = std::make_unique<MainWindow> (*engine);
    }

    void shutdown() override
    {
        window.reset();
        engine.reset();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

    void systemRequestedQuit() override { quit(); }

private:
    ZapadaLookAndFeel lookAndFeel;
    std::unique_ptr<te::Engine> engine;
    std::unique_ptr<MainWindow> window;
};
} // namespace zapada

START_JUCE_APPLICATION (zapada::ZapadaApplication)
