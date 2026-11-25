#include "PluginProcessor.h"
#include "AudioImport.h"
#include "PluginEditor.h"

static const juce::StringArray rateNames { "1/8", "1/8T", "1/16", "1/16T", "1/32" };
static const double rateBeats[] { 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
static const int repeatValues[] { 2, 4, 8 };

juce::AudioProcessorValueTreeState::ParameterLayout StutterVoxProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = [&] (const char* id, const char* name, float def)
    { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.f, 100.f, 1.f), def)); };
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "REPEATS", 1 }, "Repeats", StringArray { "2", "4", "8" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "RATE", 1 }, "Rate", rateNames, 2));
    pct ("FADE_IN", "Fade In", 30.f);
    pct ("PAN", "Pan", 50.f);
    pct ("OUTPUT", "Output", 100.f);
    pct ("CHORUS", "Chorus Depth", 50.f);  pct ("CHORUS_MIX", "Chorus Mix", 100.f);
    pct ("PHONE", "Phone Tone", 50.f);     pct ("PHONE_MIX", "Phone Mix", 100.f);
    pct ("BACKVERB", "Backverb Size", 50.f); pct ("BACKVERB_MIX", "Backverb Mix", 100.f);
    auto onOff = [&] (const char* id, const char* name)
    { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, false)); };   // effects start OFF
    onOff ("CHORUS_ON", "Chorus On"); onOff ("PHONE_ON", "Phone On"); onOff ("BACKVERB_ON", "Backverb On");
    // Backverb mode: CLASSIC (swell into the first repeat only), BUILD (riser over all repeats, ends where the vocal line starts),
    // BUILD + WORD (riser also runs over the word and ends where the word ends)
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "BACKVERB_MODE", 1 }, "Backverb Mode", StringArray { "CLASSIC", "BUILD", "BUILD+WORD" }, 0));
    // Sound mode: off = CURRENT (this plugin's own sound), on = ORIGINAL (matches the reference tool, measured from its renders)
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "ORIGINAL_MODE", 1 }, "Original Mode", false));
    return l;
}

StutterVoxProcessor::StutterVoxProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    scope.assign (2048, 0.f);
}

bool StutterVoxProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && l.getMainInputChannelSet() == juce::AudioChannelSet::stereo();
}

void StutterVoxProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    recBuf.setSize (2, (int) (sr * maxRecordSeconds)); recBuf.clear();
    recPos = 0;
    recording = false; pendingCapture = false; stagePending = false; playing = false;
}

// ---------------------------------------------------------------------------
//  AUDIO THREAD
// ---------------------------------------------------------------------------
void StutterVoxProcessor::finishRecording()
{
    recording = false;
    stageLen = recPos;
    ++stageId;
    stagePending = true;      // the message thread trims + stores it (syncCapture)
}

void StutterVoxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    if (numCh < 1) return;

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto ts = pos->getTimeSignature()) { tsNum = ts->numerator; tsDen = ts->denominator; }
        }

    for (const auto m : midi)
        if (m.getMessage().isNoteOn() && m.getMessage().getNoteNumber() == 60) pendingCapture = true;   // C3 = CAPTURE

    // CAPTURE: start / stop recording
    if (pendingCapture.exchange (false))
    {
        if (! recording.load()) { recPos = 0; recSamples = 0; playing = false; recording = true; }
        else                      finishRecording();
    }

    // while recording, the track from FL Studio keeps passing through and is written to recBuf
    if (recording.load())
    {
        const int m = juce::jmin (n, recBuf.getNumSamples() - recPos);
        for (int c = 0; c < 2; ++c)
            if (m > 0) recBuf.copyFrom (c, recPos, buffer, juce::jmin (c, numCh - 1), 0, m);
        recPos += m;
        recSamples = recPos;
        if (recPos >= recBuf.getNumSamples()) finishRecording();     // max length reached
    }

    // PLAY WORD / PREVIEW: replaces the input while it plays
    if (playing.load())
    {
        const juce::SpinLock::ScopedTryLockType lock (playLock);
        if (lock.isLocked())
        {
            int pos = playPos.load();
            for (int i = 0; i < n && pos < playLen; ++i, ++pos)
                for (int c = 0; c < juce::jmin (2, numCh); ++c)
                    buffer.setSample (c, i, playBuf.getSample (c, pos));
            playPos = pos;
            if (pos >= playLen) playing = false;
        }
    }

    { const juce::SpinLock::ScopedLockType lock (scopeLock);
      for (int i = 0; i < n; i += 4) { scope[(size_t) scopePos] = buffer.getSample (0, i); scopePos = (scopePos + 1) % (int) scope.size(); } }
}

// ---------------------------------------------------------------------------
//  MESSAGE THREAD: take over a finished recording
// ---------------------------------------------------------------------------
void StutterVoxProcessor::syncCapture()
{
    if (! stagePending.load() || recording.load()) return;

    const int id  = stageId.load();
    const int len = juce::jmin (stageLen.load(), recBuf.getNumSamples());
    if (len <= 0) { stagePending = false; return; }

    juce::AudioBuffer<float> tmp (2, len);
    for (int c = 0; c < 2; ++c) tmp.copyFrom (c, 0, recBuf, c, 0, len);
    if (recording.load() || stageId.load() != id) return;           // a new take started meanwhile

    stagePending = false;
    commitWord (tmp);       // nothing usable recorded: keeps the old word
}

bool StutterVoxProcessor::commitWord (const juce::AudioBuffer<float>& tmp)
{
    const int len = tmp.getNumSamples();
    if (len <= 0) return false;

    // cut silence at the start and end, so the word begins with the first sound
    const float thr = 0.003f;
    const float* l = tmp.getReadPointer (0);
    const float* r = tmp.getReadPointer (1);
    int first = -1, last = -1;
    for (int i = 0; i < len; ++i)
        if (std::abs (l[i]) > thr || std::abs (r[i]) > thr) { if (first < 0) first = i; last = i; }

    if (first < 0 || last - first < (int) (sr * 0.05)) return false;

    const int wl = last - first + 1;
    juce::AudioBuffer<float> w (2, wl);
    for (int c = 0; c < 2; ++c) w.copyFrom (c, 0, tmp, c, first, wl);

    float mx = 0.f;
    const float* wl0 = w.getReadPointer (0);
    const float* wl1 = w.getReadPointer (1);
    for (int i = 0; i < wl; ++i) mx = juce::jmax (mx, std::abs (wl0[i]), std::abs (wl1[i]));

    {
        const juce::SpinLock::ScopedLockType lock (wordLock);
        word = std::move (w);
        wordMax = mx > 0.f ? mx : 1.f;
    }
    wordLen = wl;
    apvts.state.setProperty ("selStart", 0.0, nullptr);      // new word = whole word selected
    apvts.state.setProperty ("selEnd",   1.0, nullptr);
    hasWord = true;
    ++wordVersion;
    return true;
}

bool StutterVoxProcessor::importAudioFile (const juce::File& file, juce::String& error)
{
    if (recording.load()) { error = "Stop the recording first."; return false; }

    juce::AudioBuffer<float> buf;
    if (! earoImport::load (file, sr, maxRecordSeconds, buf, error))
        return false;
    if (! commitWord (buf)) { error = "The file is silent or too short."; return false; }

    stagePending = false;      // an unprocessed recording must not replace the dropped file
    playing = false;
    return true;
}

// ---------------------------------------------------------------------------
//  OFFLINE RENDERING  (used by PLAY WORD, PREVIEW and DRAG TO DAW)
// ---------------------------------------------------------------------------
static float edgeGain (int i, int len, int eIn, int eOut)
{
    float e = 1.f;
    if (eIn  > 0 && i < eIn)         e = (float) i / (float) eIn;
    if (eOut > 0 && len - i < eOut)  e = juce::jmin (e, (float) (len - i) / (float) eOut);
    return e;
}

// ---- selection --------------------------------------------------------------
void StutterVoxProcessor::getSelection (double& a, double& b) const
{
    a = juce::jlimit (0.0, 1.0, (double) apvts.state.getProperty ("selStart", 0.0));
    b = juce::jlimit (0.0, 1.0, (double) apvts.state.getProperty ("selEnd",   1.0));
    if (b <= a) { a = 0.0; b = 1.0; }
}

double StutterVoxProcessor::getMinSelection() const
{
    const int wl = wordLen.load();
    return wl > 0 ? juce::jmax (64.0, sr * 0.02) / (double) wl : 0.0;      // at least 20 ms
}

void StutterVoxProcessor::setSelection (double a, double b)
{
    const double minF = getMinSelection();
    a = juce::jlimit (0.0, 1.0, a); b = juce::jlimit (0.0, 1.0, b);
    if (b - a < minF)
    {
        if (a + minF <= 1.0) b = a + minF;
        else { b = 1.0; a = juce::jmax (0.0, 1.0 - minF); }
    }
    apvts.state.setProperty ("selStart", a, nullptr);
    apvts.state.setProperty ("selEnd",   b, nullptr);
}

void StutterVoxProcessor::getSelectionSamples (int wl, int& s0, int& s1) const
{
    double a, b; getSelection (a, b);
    s0 = juce::jlimit (0, wl - 64, (int) std::lround (a * wl));
    s1 = juce::jlimit (s0 + 64, wl, (int) std::lround (b * wl));
}

double StutterVoxProcessor::snapPosition (double frac, bool toGrid)
{
    syncCapture();
    frac = juce::jlimit (0.0, 1.0, frac);
    const juce::SpinLock::ScopedLockType lock (wordLock);
    const int wl = word.getNumSamples();
    if (wl < 2 || word.getNumChannels() < 2) return frac;
    if (frac <= 0.0005) return 0.0;
    if (frac >= 0.9995) return 1.0;

    double pos = frac * wl;
    if (toGrid)
    {
        const double grid = 60.0 / juce::jmax (20.0, bpm.load()) * rateBeats[(int) p ("RATE")] * sr;
        if (grid > 1.0) pos = std::round (pos / grid) * grid;
    }
    if (pos <= 1.0)      return 0.0;
    if (pos >= wl - 1.0) return 1.0;

    // nearest zero crossing within +-1.5 ms, so the cut points do not click
    const int idx = (int) std::lround (pos), range = (int) (sr * 0.0015);
    const float* l = word.getReadPointer (0);
    const float* r = word.getReadPointer (1);
    auto crosses = [&] (int i)
    {
        if (i < 1 || i >= wl) return false;
        const float a = l[i - 1] + r[i - 1], b = l[i] + r[i];
        return (a <= 0.f) != (b <= 0.f);
    };
    for (int d = 0; d <= range; ++d)
    {
        if (crosses (idx - d)) return (double) (idx - d) / wl;
        if (crosses (idx + d)) return (double) (idx + d) / wl;
    }
    return pos / wl;
}

void StutterVoxProcessor::getWavePeaks (std::vector<float>& out, double v0, double v1, int cols)
{
    syncCapture();
    out.assign ((size_t) juce::jmax (0, cols), 0.f);
    const juce::SpinLock::ScopedLockType lock (wordLock);
    const int wl = word.getNumSamples();
    if (wl <= 0 || cols <= 0 || word.getNumChannels() < 2) return;
    const int a = juce::jlimit (0, wl - 1, (int) (v0 * wl)), b = juce::jlimit (a + 1, wl, (int) (v1 * wl));
    const float* l = word.getReadPointer (0);
    const float* r = word.getReadPointer (1);
    const float inv = 1.f / wordMax;
    for (int x = 0; x < cols; ++x)
    {
        const int i0 = a + (int) ((juce::int64) (b - a) * x / cols);
        const int i1 = juce::jmax (i0 + 1, a + (int) ((juce::int64) (b - a) * (x + 1) / cols));
        float m = 0.f;
        for (int i = i0; i < i1 && i < wl; ++i) m = juce::jmax (m, std::abs (l[i]), std::abs (r[i]));
        out[(size_t) x] = juce::jmin (1.f, m * inv);
    }
}

void StutterVoxProcessor::getWetPeaks (std::vector<float>& out, int cols)
{
    out.assign ((size_t) juce::jmax (0, cols), 0.f);
    if (cols <= 0 || ! hasWord.load() || recording.load()) return;
    PlayMap pm;
    auto b = renderPattern (&pm, true);          // only the edited part is shown
    const int n = b.getNumSamples();
    if (n <= 0 || b.getNumChannels() < 2) return;
    wetLanding = juce::jlimit (0.0, 1.0, (double) (pm.lead + pm.s0 + pm.stut) / (double) n);
    const float* l = b.getReadPointer (0);
    const float* r = b.getReadPointer (1);
    float mx = 1.0e-6f;
    for (int x = 0; x < cols; ++x)
    {
        const int i0 = (int) ((juce::int64) n * x / cols);
        const int i1 = juce::jmax (i0 + 1, (int) ((juce::int64) n * (x + 1) / cols));
        float m = 0.f;
        for (int i = i0; i < i1 && i < n; ++i) m = juce::jmax (m, std::abs (l[i]), std::abs (r[i]));
        out[(size_t) x] = m; mx = juce::jmax (mx, m);
    }
    wetSeconds = (double) n / sr;
    wetPeakDb  = 20.0 * std::log10 ((double) mx);
    for (auto& v : out) v = juce::jmin (1.f, v / mx);
}

juce::String StutterVoxProcessor::getEditKey() const
{
    juce::String k;
    for (auto* id : { "REPEATS", "RATE", "FADE_IN", "PAN", "OUTPUT", "CHORUS_ON", "CHORUS", "CHORUS_MIX",
                      "PHONE_ON", "PHONE", "PHONE_MIX", "BACKVERB_ON", "BACKVERB", "BACKVERB_MIX", "BACKVERB_MODE", "ORIGINAL_MODE" })
        if (auto* v = apvts.getRawParameterValue (id)) k << juce::String (v->load(), 3) << ";";
    double a, b; getSelection (a, b);
    k << juce::String (a, 5) << ";" << juce::String (b, 5) << ";" << juce::String (bpm.load(), 2) << ";" << wordVersion.load();
    return k;
}

double StutterVoxProcessor::getPlayhead() const
{
    const int wl = wordLen.load();
    if (! playing.load() || wl <= 0) return -1.0;
    const int t = playPos.load() - playMap.lead;
    double wp;
    if (t < playMap.s0)                        wp = t;
    else if (t < playMap.s0 + playMap.stut)    wp = playMap.s0 + (t - playMap.s0) % juce::jmax (1, playMap.sl);   // inside the repeated slice
    else                                       wp = t - playMap.stut;
    return juce::jlimit (0.0, 1.0, wp / (double) wl);
}

// ---- rendering ----------------------------------------------------------------
juce::AudioBuffer<float> StutterVoxProcessor::renderWord (PlayMap* map)
{
    syncCapture();
    juce::AudioBuffer<float> w;
    { const juce::SpinLock::ScopedLockType lock (wordLock); w.makeCopyOf (word); }
    const int n = w.getNumSamples();
    if (n <= 0 || w.getNumChannels() < 2) return {};

    const int edge = juce::jmin (64, n / 4);
    const float g = p ("OUTPUT") / 100.f;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < n; ++i)
            w.setSample (c, i, w.getSample (c, i) * edgeGain (i, n, edge, edge) * g);
    if (map) *map = { 0, n + 1, 0, 1 };
    return w;
}

juce::AudioBuffer<float> StutterVoxProcessor::renderSelection (PlayMap* map)
{
    syncCapture();
    juce::AudioBuffer<float> w;
    { const juce::SpinLock::ScopedLockType lock (wordLock); w.makeCopyOf (word); }
    const int wl = w.getNumSamples();
    if (wl < 64 || w.getNumChannels() < 2) return {};

    int s0, s1; getSelectionSamples (wl, s0, s1);
    const int len = s1 - s0, edge = juce::jmin (64, len / 4);
    const float g = p ("OUTPUT") / 100.f;
    juce::AudioBuffer<float> out (2, len);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < len; ++i)
            out.setSample (c, i, w.getSample (c, s0 + i) * edgeGain (i, len, edge, edge) * g);
    if (map) *map = { -s0, wl + 1, 0, 1 };
    return out;
}

// Only the selected range is edited. Everything before and after it stays the original:
//   [original before] [stutter of the selection + selection, with effects] [original after]
juce::AudioBuffer<float> StutterVoxProcessor::renderPattern (PlayMap* map, bool editedOnly)
{
    syncCapture();
    juce::AudioBuffer<float> w;
    { const juce::SpinLock::ScopedLockType lock (wordLock); w.makeCopyOf (word); }
    const int wl = w.getNumSamples();
    if (wl < 64 || w.getNumChannels() < 2) return {};

    int s0, s1; getSelectionSamples (wl, s0, s1);
    const int segLen = s1 - s0;
    const int    reps  = repeatValues[(int) p ("REPEATS")];
    const double beat  = 60.0 / juce::jmax (20.0, bpm.load());
    const int    slot  = juce::jlimit (64, segLen, (int) (beat * rateBeats[(int) p ("RATE")] * sr));   // grid length of one repeat
    // ORIGINAL mode: the audible slice is capped at 131 ms (measured), so 1/8 leaves a gap in every slot and 1/16 fills it
    const bool   orig  = p ("ORIGINAL_MODE") >= 0.5f;
    const int    slLen = orig ? juce::jmin (slot, juce::jmax (64, (int) (0.131 * sr))) : slot;
    const float  fade  = p ("FADE_IN") / 100.f, pan = p ("PAN") / 100.f;

    // 1) the edited part: the first slice of the selection repeated N times, then the whole selection
    const int M = reps * slot + segLen;
    juce::AudioBuffer<float> mid (2, M); mid.clear();
    const int edge = juce::jmin (64, slLen / 4);

    // ORIGINAL: PHONE is applied to the slice itself, before fade and pan (so the fade is not squashed by the saturation)
    const float phoneAmt = p ("PHONE_ON") < 0.5f ? 0.f : p ("PHONE") / 100.f * p ("PHONE_MIX") / 100.f;
    juce::AudioBuffer<float> sliceSrc (2, slLen);
    for (int c = 0; c < 2; ++c) for (int i = 0; i < slLen; ++i) sliceSrc.setSample (c, i, w.getSample (c, s0 + i));
    if (orig && phoneAmt > 0.f)
    {
        juce::AudioBuffer<float> f; f.makeCopyOf (sliceSrc);
        for (int c = 0; c < 2; ++c)
        {
            juce::dsp::ProcessorChain<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Filter<float>> chain;
            chain.prepare ({ sr, (juce::uint32) slLen, 1 });
            *chain.get<0>().coefficients = *juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, 750.0f, 0.7f);
            *chain.get<1>().coefficients = *juce::dsp::IIR::Coefficients<float>::makeLowPass  (sr, 2200.0f, 1.5f);
            float* d = f.getWritePointer (c);
            juce::dsp::AudioBlock<float> bl (&d, 1, (size_t) slLen);
            chain.process (juce::dsp::ProcessContextReplacing<float> (bl));
        }
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < slLen; ++i)
                sliceSrc.setSample (c, i, sliceSrc.getSample (c, i) * (1.f - phoneAmt) + std::tanh (2.4f * f.getSample (c, i)) * 0.62f * phoneAmt);
    }

    for (int r = 0; r < reps; ++r)
    {
        const float prog = reps > 1 ? (float) r / (float) (reps - 1) : 1.f;
        float gain = 1.f - fade + fade * prog;                                   // fade in across repeats
        if (orig) gain = gain * gain * gain;                                      // ORIGINAL: cubic curve (measured)
        const float pp   = (r % 2 == 0 ? -1.f : 1.f) * (pan - 0.5f) * 2.f;       // alternate pan per repeat
        const float boost = orig ? 1.f : 1.414f;
        const float gl = gain * std::sqrt (0.5f * (1.f - pp)) * boost;
        const float gr = gain * std::sqrt (0.5f * (1.f + pp)) * boost;
        for (int i = 0; i < slLen; ++i)
        {
            const float e = edgeGain (i, slLen, edge, edge);
            mid.setSample (0, r * slot + i, sliceSrc.getSample (0, i) * gl * e);
            mid.setSample (1, r * slot + i, sliceSrc.getSample (1, i) * gr * e);
        }
    }
    const int sedge = juce::jmin (64, segLen / 4);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < segLen; ++i)
            mid.setSample (c, reps * slot + i, w.getSample (c, s0 + i) * edgeGain (i, segLen, sedge, sedge));

    // Effects only touch the stutter repeats; the word after them stays clean (same as the web app)
    const int S = reps * slot;

    // BUILD mode: the riser is made from the whole stutter block (before PHONE / CHORUS)
    const int  bvMode    = (int) p ("BACKVERB_MODE");          // 0 CLASSIC, 1 BUILD, 2 BUILD+WORD
    const bool buildMode = bvMode >= 1, withWord = bvMode == 2;
    const int  riserSrc  = withWord ? S + segLen : S;          // BUILD+WORD: the word is part of the riser source (it is not touched by the effects)
    juce::AudioBuffer<float> stutDry;
    if (buildMode) { stutDry.setSize (2, riserSrc); for (int c = 0; c < 2; ++c) stutDry.copyFrom (c, 0, mid, c, 0, riserSrc); }

    // 2) PHONE: band-limit + saturation (only on the stutter repeats)
    const float phone = (orig || p ("PHONE_ON") < 0.5f) ? 0.f : p ("PHONE") / 100.f * p ("PHONE_MIX") / 100.f;   // ORIGINAL: done per slice above
    if (phone > 0.f)
    {
        juce::AudioBuffer<float> f; f.makeCopyOf (mid);
        for (int c = 0; c < 2; ++c)
        {
            juce::dsp::ProcessorChain<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Filter<float>> chain;
            chain.prepare ({ sr, (juce::uint32) S, 1 });
            *chain.get<0>().coefficients = *juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, 480.0f, 0.9f);
            *chain.get<1>().coefficients = *juce::dsp::IIR::Coefficients<float>::makeLowPass  (sr, 3000.0f, 0.9f);
            float* d = f.getWritePointer (c);
            juce::dsp::AudioBlock<float> bl (&d, 1, (size_t) S);
            chain.process (juce::dsp::ProcessContextReplacing<float> (bl));
        }
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < S; ++i)
            {
                const float wet = std::tanh (2.4f * f.getSample (c, i)) * 0.85f;
                mid.setSample (c, i, mid.getSample (c, i) * (1.f - phone) + wet * phone);
            }
    }

    // 3) CHORUS
    const float ch = p ("CHORUS_ON") < 0.5f ? 0.f : p ("CHORUS") / 100.f;
    if (ch > 0.f)
    {
        constexpr int chunk = 512;
        juce::dsp::Chorus<float> chorus;
        chorus.prepare ({ sr, (juce::uint32) chunk, 2 });
        chorus.setCentreDelay (20.f); chorus.setRate (0.9f); chorus.setFeedback (0.f);
        chorus.setDepth (0.2f + 0.6f * ch);
        chorus.setMix (0.5f * ch * p ("CHORUS_MIX") / 100.f);
        juce::dsp::AudioBlock<float> all (mid);
        for (int s = 0; s < S; s += chunk)
        {
            auto sub = all.getSubBlock ((size_t) s, (size_t) juce::jmin (chunk, S - s));
            chorus.process (juce::dsp::ProcessContextReplacing<float> (sub));
        }
    }

    // 4) put the pieces together: [original before] [edited part] [original after]
    const float vb  = p ("BACKVERB_ON") < 0.5f ? 0.f : p ("BACKVERB") / 100.f;
    const int   pre = vb > 0.f ? (int) (beat * (vb > 0.5f ? 2.0 : 1.0) * sr) : 0;   // room for the backverb swell
    const int   offset = juce::jmax (0, pre - s0);
    const int   outLen = offset + wl + reps * slot;
    juce::AudioBuffer<float> out (2, outLen); out.clear();

    const int before = s0, after = wl - s1;
    const int bEdge = juce::jmin (64, juce::jmax (1, before / 4)), aEdge = juce::jmin (64, juce::jmax (1, after / 4));
    for (int c = 0; c < 2; ++c)
    {
        if (! editedOnly)
            for (int i = 0; i < before; ++i) out.setSample (c, offset + i, w.getSample (c, i) * edgeGain (i, before, 0, bEdge));
        for (int i = 0; i < M; ++i)      out.setSample (c, offset + s0 + i, mid.getSample (c, i));
        if (! editedOnly)
            for (int i = 0; i < after; ++i)  out.setSample (c, offset + s0 + M + i, w.getSample (c, s1 + i) * edgeGain (i, after, aEdge, 0));
    }

    // 5) BACKVERB: reverse reverb (the riser).
    //    CLASSIC: made from the FIRST stutter slice only, swells into the first repeat and ends there.
    //    BUILD:   made from ALL stutter repeats. It starts `pre` before the stutter, runs in parallel with
    //             every repeat and ends exactly where the real vocal line (the selection) starts.
    //    BUILD+WORD: same, but the selection (the word) is part of the source, so the riser keeps rising
    //             through the word and ends where the word ends (the word itself still plays dry on top).
    if (vb > 0.f)
    {
        const int srcLen = buildMode ? riserSrc : slLen;
        const int len2 = srcLen + pre;
        juce::AudioBuffer<float> rev (2, len2); rev.clear();
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < srcLen; ++i)
                rev.setSample (c, i, buildMode ? stutDry.getSample (c, srcLen - 1 - i)
                                               : w.getSample (c, s0 + slLen - 1 - i));

        constexpr int chunk = 512;
        juce::dsp::Reverb reverb;
        reverb.prepare ({ sr, (juce::uint32) chunk, 2 });
        juce::dsp::Reverb::Parameters rp;
        rp.roomSize = 0.5f + 0.5f * vb; rp.damping = 0.4f; rp.width = 1.f;
        rp.wetLevel = 0.5f; rp.dryLevel = 0.f;
        reverb.setParameters (rp);
        juce::dsp::AudioBlock<float> all (rev);
        for (int s = 0; s < len2; s += chunk)
        {
            auto sub = all.getSubBlock ((size_t) s, (size_t) juce::jmin (chunk, len2 - s));
            reverb.process (juce::dsp::ProcessContextReplacing<float> (sub));
        }

        const float wetGain = p ("BACKVERB_MIX") / 100.f * (0.4f + 0.6f * vb);
        const int   fadeIn  = juce::jmax (1, (int) (0.005 * sr));
        const int   fadeOut = juce::jmax (1, (int) (0.003 * sr));     // BUILD: clean landing on the vocal line
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < len2; ++k)
            {
                float wet = rev.getSample (c, len2 - 1 - k) * wetGain;
                if (k < fadeIn) wet *= (float) k / (float) fadeIn;
                if (buildMode)
                {
                    const float t = (float) k / (float) len2;
                    wet *= 0.25f + 0.75f * t * std::sqrt (t);            // rising build up to the landing
                    if (len2 - k < fadeOut) wet *= (float) (len2 - k) / (float) fadeOut;
                }
                out.addSample (c, offset + s0 - pre + k, wet);
            }
    }

    out.applyGain (p ("OUTPUT") / 100.f);

    if (editedOnly)
    {
        // keep only [backverb swell][stutter][selection]; no original before or after
        const int c0 = juce::jmax (0, offset + s0 - pre);
        const int c1 = juce::jmin (outLen, offset + s0 + M);
        juce::AudioBuffer<float> cut (2, juce::jmax (1, c1 - c0));
        for (int c = 0; c < 2; ++c) cut.copyFrom (c, 0, out, c, c0, c1 - c0);
        if (map) *map = { offset - c0, s0, reps * slot, slot };
        return cut;
    }
    if (map) *map = { offset, s0, reps * slot, slot };
    return out;
}

void StutterVoxProcessor::startPlayback (juce::AudioBuffer<float>&& b, const PlayMap& m)
{
    if (b.getNumSamples() <= 0) return;
    {
        const juce::SpinLock::ScopedLockType lock (playLock);
        playBuf = std::move (b);
        playLen = playBuf.getNumSamples();
        playPos = 0;
        playMap = m;
    }
    playing = true;
}

void StutterVoxProcessor::playWord()
{ if (hasWord.load() && ! recording.load()) { PlayMap m; auto b = renderWord (&m);      playKind = 1; startPlayback (std::move (b), m); } }
void StutterVoxProcessor::playSelection()
{ if (hasWord.load() && ! recording.load()) { PlayMap m; auto b = renderSelection (&m); playKind = 2; startPlayback (std::move (b), m); } }
void StutterVoxProcessor::preview()
{ if (hasWord.load() && ! recording.load()) { PlayMap m; auto b = renderPattern (&m, true);   playKind = 3; startPlayback (std::move (b), m); } }

juce::File StutterVoxProcessor::renderToWav()
{
    if (! hasWord.load()) return {};
    auto edit = renderPattern (nullptr);
    if (edit.getNumSamples() <= 0) return {};

    // round the clip up to whole bars so it stays grid-aligned in the DAW
    const double beatsPerBar = (double) tsNum.load() * 4.0 / (double) juce::jmax (1, tsDen.load());
    const int bar = juce::jmax (1, (int) (60.0 / juce::jmax (20.0, bpm.load()) * beatsPerBar * sr));
    const int len = ((edit.getNumSamples() + bar - 1) / bar) * bar;
    juce::AudioBuffer<float> out (2, len); out.clear();
    for (int c = 0; c < 2; ++c) out.copyFrom (c, 0, edit, c, 0, edit.getNumSamples());

    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory)
                 .getNonexistentChildFile ("EaroStutterVox_" + juce::String (juce::roundToInt (bpm.load())) + "bpm", ".wav");
    juce::WavAudioFormat wav;
    if (auto os = std::unique_ptr<juce::FileOutputStream> (f.createOutputStream()))
        if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0)))
        { os.release(); w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples()); }
    return f;
}

// ---------------------------------------------------------------------------
juce::String StutterVoxProcessor::getSourceLabel() const
{
    const auto pattern = juce::String (repeatValues[(int) p ("REPEATS")]) + juce::String::fromUTF8 ("\xc3\x97 ") + rateNames[(int) p ("RATE")];
    if (recording.load())
        return "Recording... " + juce::String (recSamples.load() / sr, 1) + " s | " + pattern;
    if (hasWord.load())
    {
        const double total = wordLen.load() / sr;
        double a, b; getSelection (a, b);
        auto label = "Captured word " + juce::String (total, 2) + " s";
        if (a > 0.0005 || b < 0.9995)
            label = "Selection " + juce::String (a * total, 2) + juce::String::fromUTF8 (" \xe2\x80\x93 ") + juce::String (b * total, 2)
                    + " s (" + juce::String ((b - a) * total, 2) + " s)";
        return label + " | " + pattern;
    }
    return "Waiting for capture | " + pattern;
}

void StutterVoxProcessor::getScope (std::vector<float>& out)
{
    const juce::SpinLock::ScopedLockType lock (scopeLock);
    out.resize (scope.size());
    for (size_t i = 0; i < scope.size(); ++i) out[i] = scope[(i + (size_t) scopePos) % scope.size()];
}

void StutterVoxProcessor::getStateInformation (juce::MemoryBlock& d)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, d);
}
void StutterVoxProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size)) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* StutterVoxProcessor::createEditor() { return new StutterVoxEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StutterVoxProcessor(); }
