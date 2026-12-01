#include "engine/Session.h"
#include "engine/ZapadaEngine.h"
#include "ui/MainComponent.h"
#include "ui/ZapadaLookAndFeel.h"

namespace zapada
{
class MainWindow : public juce::DocumentWindow
{
public:
    explicit MainWindow (Session& session)
        : DocumentWindow ("Zapada", theme::background, DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new MainComponent (session), true);
        setResizable (true, true);
        setResizeLimits (1000, 640, 4000, 3000);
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

        ZapadaUIBehaviour* ui = nullptr;
        engine = createEngine (&ui);
        session = std::make_unique<Session> (*engine);
        window = std::make_unique<MainWindow> (*session);

        if (ui != nullptr)
            ui->onWarning = [] (const juce::String& m) { DBG ("Tracktion: " << m); };
    }

    void shutdown() override
    {
        window.reset();
        session.reset();
        engine.reset();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

    void systemRequestedQuit() override { quit(); }

private:
    ZapadaLookAndFeel lookAndFeel;
    std::unique_ptr<te::Engine> engine;
    std::unique_ptr<Session> session;
    std::unique_ptr<MainWindow> window;
};
} // namespace zapada

START_JUCE_APPLICATION (zapada::ZapadaApplication)
