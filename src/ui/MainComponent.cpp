#include "MainComponent.h"
#include "engine/Text.h"
#include "SettingsDialog.h"

namespace zapada
{
MainComponent::MainComponent (Session& s)
    : session (s), loop (s), bar (s), strip (s), loopView (s, loop), proView (s)
{
    setWantsKeyboardFocus (true);

    addAndMakeVisible (bar);
    addAndMakeVisible (strip);
    addAndMakeVisible (loopView);
    addChildComponent (proView);
    addAndMakeVisible (status);

    status.setColour (juce::Label::textColourId, theme::dim);
    status.setFont (juce::FontOptions (12.5f));

    bar.onModeChanged = [this] (AppMode m) { setMode (m); };
    bar.onProjectMenu = [this] { showProjectMenu(); };
    bar.onSettings = [this] { SettingsDialog::show (session); };
    bar.onStopPressed = [this] { loop.stopAll(); };

    loopView.onSongCreated = [this]
    {
        proView.rebuild();
        bar.setMode (AppMode::pro, false);
        setMode (AppMode::pro);
        showMessage (u8"Listo: las escenas están en la línea de tiempo. Podés grabar encima, mezclar y exportar."_s);
    };

    session.onEditClosing = [this] { proView.releaseEdit(); };
    session.onEditReplaced = [this] { needsRebuild = true; editReplaced = true; };
    session.onTracksChanged = [this] { needsRebuild = true; };
    session.onMessage = [this] (const juce::String& m) { showMessage (m); };
    session.getKeyboards().onNewKeyboard = [this] (const KeyboardRecord& rec) { strip.pickInstrument (rec.id, true); };
    loop.onChanged = [this] { loopView.repaint(); };

    setMode (AppMode::loop);
    setSize (1240, 780);
    startTimerHz (30);
}

MainComponent::~MainComponent()
{
    stopTimer();
    session.onEditClosing = nullptr;
    session.onEditReplaced = nullptr;
    session.onTracksChanged = nullptr;
    session.onMessage = nullptr;
    session.getKeyboards().onNewKeyboard = nullptr;
}

void MainComponent::showMessage (const juce::String& m)
{
    message = m;
    messageUntil = juce::Time::getMillisecondCounter() + 7000;
    status.setText (message, juce::dontSendNotification);
    status.setColour (juce::Label::textColourId, theme::warn);
}

void MainComponent::setMode (AppMode m)
{
    bar.setMode (m, false);
    loopView.setVisible (m == AppMode::loop);
    proView.setVisible (m == AppMode::pro);

    if (m == AppMode::pro)
        proView.rebuild();

    resized();
}

void MainComponent::rebuildAll()
{
    needsRebuild = false;

    if (editReplaced)
    {
        editReplaced = false;
        proView.resetForNewEdit();
    }

    strip.rebuild();
    loopView.rebuild();
    proView.rebuild();
}

void MainComponent::timerCallback()
{
    if (needsRebuild)
        rebuildAll();

    bar.refresh();

    if (getMode() == AppMode::pro)
        proView.refresh();
    else
        loopView.refresh();

    const auto now = juce::Time::getMillisecondCounter();

    if (message.isNotEmpty() && now > messageUntil)
    {
        message = {};
        status.setColour (juce::Label::textColourId, theme::dim);
    }

    if (message.isEmpty() && ++tick % 30 == 0)
    {
        auto text = AudioSetup::describeCurrentDevice (session.getEngine());

        if (session.isRecording())
            text = u8"Grabando…   "_s + text;

        if (status.getText() != text)
            status.setText (text, juce::dontSendNotification);
    }
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);
}

void MainComponent::resized()
{
    auto r = getLocalBounds();
    bar.setBounds (r.removeFromTop (58));
    status.setBounds (r.removeFromBottom (24).reduced (12, 0));
    strip.setBounds (r.removeFromTop (100).reduced (8, 6));
    loopView.setBounds (r);
    proView.setBounds (r);
}

bool MainComponent::keyPressed (const juce::KeyPress& k)
{
    const auto mods = k.getModifiers();

    if (k == juce::KeyPress::spaceKey)
    {
        session.togglePlay();
        return true;
    }

    if (k.getKeyCode() == 'R' && ! mods.isAnyModifierKeyDown())
    {
        session.toggleRecord();
        return true;
    }

    if (mods.isCommandDown() && k.getKeyCode() == 'S')
    {
        session.saveProject();
        showMessage ("Proyecto guardado.");
        return true;
    }

    if (mods.isCommandDown() && k.getKeyCode() == 'Z')
    {
        if (mods.isShiftDown())
            session.getEdit().getUndoManager().redo();
        else
            session.getEdit().getUndoManager().undo();

        needsRebuild = true;
        return true;
    }

    return false;
}

//==============================================================================
void MainComponent::askProjectName (const juce::String& title, const juce::String& initial, std::function<void (juce::String)> done)
{
    auto* w = new juce::AlertWindow (title, "Nombre del proyecto:", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", initial);
    w->addButton ("Aceptar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, done] (int r)
    {
        if (r == 1)
            done (w->getTextEditorContents ("name"));
    }), true);
}

void MainComponent::showProjectMenu()
{
    juce::PopupMenu recent;
    const auto projects = session.listProjects();

    for (int i = 0; i < projects.size() && i < 20; ++i)
        recent.addItem (1000 + i, projects[i].getFileNameWithoutExtension());

    juce::PopupMenu m;
    m.addItem (1, "Proyecto nuevo");
    m.addSubMenu ("Abrir proyecto", recent, projects.size() > 0);
    m.addItem (2, "Guardar                    Cmd/Ctrl+S");
    m.addItem (3, u8"Guardar como…"_s);
    m.addSeparator();
    m.addItem (4, u8"Exportar a WAV…"_s);
    m.addItem (5, u8"Importar audio en una pista nueva…"_s);
    m.addSeparator();
    m.addItem (6, "Deshacer                   Cmd/Ctrl+Z");
    m.addItem (7, "Rehacer                    Cmd/Ctrl+Shift+Z");
    m.addSeparator();
    m.addItem (8, "Abrir la carpeta de proyectos");
    m.addItem (9, u8"Créditos y licencias"_s);

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&bar), [this, projects] (int r)
    {
        if (r == 1)
        {
            loop.stopAll();
            session.saveProject();
            session.newProject();
        }
        else if (r >= 1000 && r - 1000 < projects.size())
        {
            loop.stopAll();
            session.saveProject();
            session.openProject (projects[r - 1000]);
        }
        else if (r == 2)  { session.saveProject(); showMessage ("Proyecto guardado."); }
        else if (r == 3)
        {
            askProjectName ("Guardar como", session.getProjectName(), [this] (juce::String name)
            {
                if (session.saveProjectAs (name))
                    showMessage (u8"Guardado como «"_s + session.getProjectName() + u8"»."_s);
            });
        }
        else if (r == 4)  exportWav();
        else if (r == 5)  importAudio();
        else if (r == 6)  { session.getEdit().getUndoManager().undo(); needsRebuild = true; }
        else if (r == 7)  { session.getEdit().getUndoManager().redo(); needsRebuild = true; }
        else if (r == 8)  { Session::getProjectsFolder().createDirectory(); Session::getProjectsFolder().revealToUser(); }
        else if (r == 9)  SettingsDialog::show (session, SettingsDialog::credits);
    });
}

void MainComponent::exportWav()
{
    auto chooser = std::make_shared<juce::FileChooser> ("Exportar a WAV",
                                                         Session::getProjectsFolder().getChildFile (session.getProjectName() + ".wav"),
                                                         "*.wav");

    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, chooser] (const juce::FileChooser& fc)
                          {
                              auto f = fc.getResult();

                              if (f == juce::File())
                                  return;

                              if (! f.hasFileExtension ("wav"))
                                  f = f.withFileExtension ("wav");

                              showMessage (u8"Exportando…"_s);
                              juce::String error;

                              if (session.exportWav (f, 24, error))
                                  showMessage ("Exportado: " + f.getFullPathName());
                              else
                                  showMessage (error);
                          });
}

void MainComponent::importAudio()
{
    auto chooser = std::make_shared<juce::FileChooser> (u8"Elegí un archivo de audio"_s, juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, chooser] (const juce::FileChooser& fc)
                          {
                              auto f = fc.getResult();

                              if (! f.existsAsFile())
                                  return;

                              te::AudioFile af (session.getEngine(), f);

                              if (af.getLength() <= 0.0)
                              {
                                  showMessage ("No se pudo leer ese archivo de audio.");
                                  return;
                              }

                              if (auto* t = session.addAudioTrack (0))
                              {
                                  t->setName (f.getFileNameWithoutExtension());
                                  te::insertWaveClip (*t, f.getFileNameWithoutExtension(), f,
                                                      te::ClipPosition { { session.toTime (0.0), tracktion::TimeDuration::fromSeconds (af.getLength()) } },
                                                      te::DeleteExistingClips::no);
                                  session.markDirty();
                                  needsRebuild = true;
                                  setMode (AppMode::pro);
                              }
                          });
}
} // namespace zapada
