#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_basics/juce_audio_basics.h>

// Shared by Earo Backverb and Earo StutterVox: loads an audio file (drag & drop) into a stereo buffer
// at the plugin's sample rate. Message thread only (decodes the file synchronously).
namespace earoImport
{
inline bool hasSupportedExtension (const juce::File& f)
{
    static const juce::StringArray ext { ".wav", ".wave", ".aif", ".aiff", ".flac", ".ogg", ".mp3" };
    return ext.contains (f.getFileExtension().toLowerCase());
}

/** Reads `file`, converts to stereo, resamples to `targetRate` and cuts it at `maxSeconds`.
    Fails (with a short message in `error`) when the file cannot be read or is silent. */
inline bool load (const juce::File& file, double targetRate, double maxSeconds,
                  juce::AudioBuffer<float>& out, juce::String& error)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0 || targetRate <= 0.0)
    {
        error = "This file could not be read.";
        return false;
    }

    const double srcRate = reader->sampleRate;
    const int srcLen = (int) juce::jmin ((juce::int64) (maxSeconds * srcRate), reader->lengthInSamples);
    if (srcLen < 16) { error = "This file is too short."; return false; }

    juce::AudioBuffer<float> src (2, srcLen + 16);      // a little zero padding for the interpolator
    src.clear();
    if (! reader->read (&src, 0, srcLen, 0, true, true))
    {
        error = "This file could not be read.";
        return false;
    }
    if (reader->numChannels < 2)                         // mono -> both channels
        src.copyFrom (1, 0, src, 0, 0, srcLen);

    float peak = 0.0f;
    for (int c = 0; c < 2; ++c) peak = juce::jmax (peak, src.getMagnitude (c, 0, srcLen));
    if (peak < 0.0032f) { error = "This file is silent."; return false; }   // -50 dBFS, same as CAPTURE

    if (std::abs (srcRate - targetRate) < 0.5)
    {
        out.setSize (2, srcLen);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, 0, src, c, 0, srcLen);
        return true;
    }

    const double ratio = srcRate / targetRate;
    const int outLen = (int) ((double) srcLen / ratio);
    if (outLen < 16) { error = "This file is too short."; return false; }
    out.setSize (2, outLen);
    for (int c = 0; c < 2; ++c)
    {
        juce::LagrangeInterpolator interp;
        interp.process (ratio, src.getReadPointer (c), out.getWritePointer (c), outLen);
    }
    return true;
}
}
