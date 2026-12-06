#pragma once

#include "AudioSetup.h"
#include "BuiltInInstruments.h"
#include "Effects.h"
#include "KeyboardManager.h"
#include "MidiCapture.h"
#include "TrackKinds.h"
#include <functional>
#include <map>
#include <memory>
#include <set>

namespace zapada
{
constexpr int numScenes = 8;

/** Todo lo que no es pantalla: el proyecto abierto, el transporte, las pistas, la mezcla y la grabación. */
class LimiterPlugin;

class Session : private juce::Timer
{
public:
    explicit Session (te::Engine&);
    ~Session() override;

    te::Engine& getEngine() noexcept                { return engine; }
    te::Edit& getEdit() noexcept                    { return *edit; }
    BuiltInInstruments& getInstruments() noexcept   { return instruments; }
    KeyboardManager& getKeyboards() noexcept        { return keyboards; }

    /** El proyecto actual se va a cerrar: la interfaz tiene que soltar todo lo que tenga de él. */
    std::function<void()> onEditClosing;
    /** Se abrió otro proyecto: la interfaz tiene que rearmarse entera. */
    std::function<void()> onEditReplaced;
    /** Se agregó, borró o cambió de lugar una pista (o cambió quién toca dónde). */
    std::function<void()> onTracksChanged;
    /** Cambió el estado del transporte (reproducir, parar, grabar). */
    std::function<void()> onTransportChanged;
    /** Algo falló y el usuario tiene que enterarse. */
    std::function<void (const juce::String&)> onMessage;

    LatencyMode getLatency() const noexcept           { return latencyMode; }
    void setLatency (LatencyMode);

    //==============================================================================
    // Proyectos
    /** Para los tests: manda todos los archivos de la app a otra carpeta. */
    static void setRootFolderForTests (const juce::File&);
    static juce::File getAppDataFolder();
    static juce::File getProjectsFolder();
    juce::File getProjectFile() const                 { return projectFile; }
    juce::String getProjectName() const               { return projectFile.getFileNameWithoutExtension(); }
    juce::Array<juce::File> listProjects() const;

    void newProject();
    bool openProject (const juce::File& tracktionEditFile);
    bool saveProject();
    bool saveProjectAs (const juce::String& newName);
    bool exportWav (const juce::File& destination, int bitDepth, juce::String& error);

    //==============================================================================
    // Transporte
    void play();
    void stop();
    void togglePlay()                                 { isPlaying() ? stop() : play(); }
    void toggleRecord();
    void rewind();
    bool isPlaying() const;
    bool isRecording() const                          { return recording; }
    double getPositionSeconds() const;
    void setPositionSeconds (double);

    double getTempo() const;
    void setTempo (double bpm);
    bool isMetronomeOn() const;
    void setMetronome (bool);
    bool isCountInOn() const;
    void setCountIn (bool);
    bool isLooping() const;
    void setLooping (bool);
    void setLoopRangeSeconds (double start, double end);
    double getBarSeconds() const;
    double quantiseBarFloor (double seconds) const;
    double quantiseBarCeil (double seconds) const;

    /** Cuántos pulsos se alinean las notas grabadas (0 = sin cuantizar; 0.25 = semicorcheas). */
    void setRecordQuantise (double beats)             { recordQuantise = beats; }
    double getRecordQuantise() const                  { return recordQuantise; }

    //==============================================================================
    // Pistas
    /** Las pistas que ve el usuario (sin los buses internos de reverb y eco). */
    std::vector<te::AudioTrack*> getTracks() const;
    te::AudioTrack* findTrack (te::EditItemID) const;

    te::AudioTrack* addAudioTrack (int inputIndex);               // 0 = micrófono, 1 = guitarra
    te::AudioTrack* addInstrumentTrack (const juce::String& instrumentId);
    void removeTrack (te::AudioTrack&);
    void renameTrack (te::AudioTrack&, const juce::String&);

    juce::String getTrackInstrumentId (te::AudioTrack&) const;
    juce::String getTrackInstrumentLabel (te::AudioTrack&) const;
    void setTrackInstrument (te::AudioTrack&, const juce::String& instrumentId);

    bool isArmed (te::AudioTrack&) const;
    void setArmed (te::AudioTrack&, bool);
    bool isMonitoring (te::AudioTrack&) const;
    void setMonitoring (te::AudioTrack&, bool);
    bool hasAudioInput() const;

    /** Este teclado pasa a tocar y grabar en esta pista. */
    void routeKeyboardTo (const juce::String& recordId, te::AudioTrack&);

    //==============================================================================
    // Mezcla
    float getVolume (te::AudioTrack&) const;                      // posición del fader 0..1
    void setVolume (te::AudioTrack&, float);
    float getPan (te::AudioTrack&) const;                         // -1..1
    void setPan (te::AudioTrack&, float);
    float getSend (te::AudioTrack&, int bus) const;               // 0..1
    void setSend (te::AudioTrack&, int bus, float level);
    te::LevelMeterPlugin* getMasterMeter();
    float getMasterVolume() const;
    void setMasterVolume (float);

    te::Plugin* addInsert (te::AudioTrack&, const juce::String& effectId);
    void removeInsert (te::AudioTrack&, te::Plugin&);

    /** Cadena de efectos libre: sobre una pista o (con nullptr) sobre el master. Los efectos van
        antes del volumen; la posición cuenta solo efectos (0 = el primero, -1 = al final). */
    te::PluginList& getChain (te::AudioTrack* trackOrMaster);
    std::vector<te::Plugin*> getChainInserts (te::AudioTrack* trackOrMaster);
    te::Plugin* addInsertAt (te::AudioTrack* trackOrMaster, const juce::String& effectId, int position);
    void moveInsert (te::AudioTrack* trackOrMaster, te::Plugin&, int newPosition);
    void removeChainInsert (te::AudioTrack* trackOrMaster, te::Plugin&);

    //==============================================================================
    // Automatización: curvas que mueven un parámetro a lo largo de la canción
    struct AutomationTarget
    {
        juce::String label;
        std::function<te::AutomatableParameter::Ptr()> resolve;     // se crea recién al elegirlo (ej. los envíos)
    };

    /** Todo lo que se puede automatizar en una pista: volumen, paneo, envíos y los parámetros de cada efecto. */
    std::vector<AutomationTarget> getAutomationTargets (te::AudioTrack&);

    /** Posicion (en getAutomationTargets) del parametro n de un efecto de la pista; -1 si no esta. */
    int getAutomationIndexFor (te::AudioTrack&, te::Plugin&, int paramIndex);

    //==============================================================================
    // Grabación de MIDI por escenas (modo Loop) y utilidades de clips
    MidiCapture& getCapture() noexcept                { return capture; }
    tracktion::TimePosition toTime (double seconds) const    { return tracktion::TimePosition::fromSeconds (seconds); }

    void markDirty()                                  { dirty = true; }

    /** Pasa una hora real (segundos, la de juce::Time) a posición del proyecto, si está sonando. */
    bool getTimelineAtWall (double wallSeconds, double& editSeconds) const;

    /** Latencia de ida y vuelta de la interfaz de audio, en segundos. */
    double getRoundTripLatencySeconds() const;

private:
    void timerCallback() override;
    void closeEdit();
    void setupEdit();
    void startRecording();
    void finishRecording();
    void armAudioInputs();
    void ensureMasterLimiter();
    te::AudioTrack* createTrackSlot (const juce::String& name);
    te::AudioTrack* getBusTrack (int bus);
    te::Plugin* findSendPlugin (te::AudioTrack&, int bus) const;
    te::Plugin* ensureSendPlugin (te::AudioTrack&, int bus);
    void handleKnob (const juce::String& recordId, int knob, float value);
    double outputLatencySeconds() const;
    void loadSettings();
    void saveSettings();

    te::Engine& engine;
    BuiltInInstruments instruments;
    KeyboardManager keyboards;
    MidiCapture capture;

    std::unique_ptr<te::Edit> edit;
    juce::File projectFile;
    std::atomic<LimiterPlugin*> masterLimiter { nullptr };
    bool recording = false;
    bool dirty = false;
    bool clickBeforeRecord = false;
    double recordStartSeconds = 0.0;
    double recordQuantise = 0.0;
    int autosaveCounter = 0;
    int takeCounter = 1;
    LatencyMode latencyMode = LatencyMode::normal;

    // perillas: no saltan de golpe; toman el control recién cuando pasan por el valor actual
    std::set<juce::String> knobPicked;
    std::map<juce::String, float> knobLast;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Session)
};
} // namespace zapada
