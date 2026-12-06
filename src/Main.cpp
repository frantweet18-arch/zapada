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

        // La ventana arranca del tamaño que entra en la pantalla (con la barra de menú y el Dock
        // de macOS), sin quedar cortada.
        auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr
                        ? juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea
                        : juce::Rectangle<int> (0, 0, 1280, 800);
        const int minW = juce::jmin (1000, area.getWidth()), minH = juce::jmin (640, area.getHeight() - 40);
        setResizeLimits (minW, minH, 8000, 6000);

        const int w = juce::jlimit (minW, juce::jmax (minW, area.getWidth() - 40), 1360);
        const int h = juce::jlimit (minH, juce::jmax (minH, area.getHeight() - 60), 840);
        centreWithSize (w, h);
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
