#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

class StutterVoxProcessor : public juce::AudioProcessor
{
public:
    static constexpr double maxRecordSeconds = 20.0;

    StutterVoxProcessor();
    void prepareToPlay (double sampleRate, int blockSize) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Earo StutterVox"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- the four buttons -------------------------------------------------
    // CAPTURE: 1st click starts recording the track coming from FL Studio,
    //          2nd click stops and keeps the recording as "the word".
    void toggleCapture() { pendingCapture = true; }
    // DROP: loads an audio file as "the word" instead of recording (message thread).
    bool importAudioFile (const juce::File& file, juce::String& error);
    // PLAY WORD: plays the captured word once, WITHOUT stutter and WITHOUT effects.
    void playWord();
    // Click in the display: plays only the selected range, dry.
    void playSelection();
    void stopPlayback() { playing = false; }
    // PREVIEW: plays the finished edit (stutter + word + effects).
    void preview();
    // DRAG TO DAW: renders exactly what PREVIEW plays to a WAV file.
    juce::File renderToWav();

    // ---- state for the editor ---------------------------------------------
    bool hasCapture() const   { return hasWord.load(); }
    bool isRecording() const  { return recording.load(); }
    bool isPlaying() const    { return playing.load(); }
    juce::String getSourceLabel() const;
    double getBpm() const     { return bpm.load(); }
    int getTimeSigNum() const { return tsNum.load(); }
    int getTimeSigDen() const { return tsDen.load(); }
    void getScope (std::vector<float>& out);   // live output, for the waveform while recording
    void syncCapture();                        // message thread: take over a finished recording

    // ---- display: captured word, selection, playhead (message thread) -------
    int    getWordVersion() const { return wordVersion.load(); }   // changes with every new capture
    void   getWavePeaks (std::vector<float>& out, double v0, double v1, int cols);   // peaks of the view v0..v1 (0..1)
    void   getWetPeaks (std::vector<float>& out, int cols);          // peaks of the edited result (stutter + effects + backverb)
    juce::String getEditKey() const;                              // changes whenever anything that affects the edit changes
    void   getSelection (double& a, double& b) const;             // selected range, 0..1 of the word
    void   setSelection (double a, double b);
    double getMinSelection() const;                               // smallest allowed selection (0..1)
    double snapPosition (double frac, bool toGrid);               // grid of the Rate + nearest zero crossing
    double getPlayhead() const;                                   // 0..1 position in the word, -1 = not playing
    double getWordSeconds() const { return wordLen.load() / sr; }
    bool   isPreviewPlaying() const { return playing.load() && playKind.load() == 3; }   // PREVIEW (not PLAY WORD / selection) is running
    double getPlayTime() const    { return playPos.load() / sr; }                         // seconds into the playing buffer
    double getWetLanding() const  { return wetLanding.load(); }                           // 0..1 where the selected part starts in the edited result
    double getWetSeconds() const  { return wetSeconds.load(); }                           // length of the edited result
    double getWetPeakDb() const   { return wetPeakDb.load(); }                            // peak of the edited result

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    float p (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    // maps a position in the played buffer back to a position in the word (for the playhead)
    struct PlayMap { int lead = 0, s0 = 0, stut = 0, sl = 1; };
    void getSelectionSamples (int wl, int& s0, int& s1) const;
    juce::AudioBuffer<float> renderPattern (PlayMap* map, bool editedOnly = false);   // original + (stutter + selection + effects) + original; editedOnly: just the edited part (backverb swell + stutter + selection)
    juce::AudioBuffer<float> renderWord (PlayMap* map);      // whole word, dry
    juce::AudioBuffer<float> renderSelection (PlayMap* map); // selection only, dry
    void startPlayback (juce::AudioBuffer<float>&&, const PlayMap&);
    void finishRecording();                     // audio thread
    bool commitWord (const juce::AudioBuffer<float>& tmp);   // message thread: trim + store as the word

    double sr = 44100.0;

    // recording (written by the audio thread)
    juce::AudioBuffer<float> recBuf;
    int recPos = 0;
    std::atomic<bool> recording { false }, pendingCapture { false }, stagePending { false };
    std::atomic<int>  stageLen { 0 }, stageId { 0 }, recSamples { 0 };

    // the captured word (written by the message thread)
    juce::AudioBuffer<float> word;
    float wordMax = 1.f;
    std::atomic<int>  wordLen { 0 }, wordVersion { 0 };
    std::atomic<bool> hasWord { false };
    juce::SpinLock wordLock;

    // playback buffer (audio thread reads, message thread swaps it)
    juce::AudioBuffer<float> playBuf;
    int playLen = 0;
    std::atomic<int>  playPos { 0 };
    PlayMap playMap;
    std::atomic<bool> playing { false };
    std::atomic<int>  playKind { 0 };                       // 1 word, 2 selection, 3 preview
    std::atomic<double> wetSeconds { 0.0 }, wetPeakDb { -180.0 }, wetLanding { 0.0 };
    juce::SpinLock playLock;

    std::atomic<double> bpm { 120.0 };
    std::atomic<int> tsNum { 4 }, tsDen { 4 };

    std::vector<float> scope; int scopePos = 0; juce::SpinLock scopeLock;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StutterVoxProcessor)
};
