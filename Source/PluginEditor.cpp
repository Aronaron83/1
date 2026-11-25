#include "PluginEditor.h"
#include "EaroFrame.h"
#include "AudioImport.h"
using namespace earo;

// ===========================================================================
//  LOOK & FEEL
// ===========================================================================
EaroLook::EaroLook()
{
    setColour (juce::ComboBox::backgroundColourId, inset);
    setColour (juce::ComboBox::outlineColourId, border);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::arrowColourId, cyan);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, cyan.withAlpha (0.3f));
    setColour (juce::PopupMenu::highlightedTextColourId, text);
    setColour (juce::Label::textColourId, text);
    setColour (juce::TextButton::textColourOffId, inset);
    setColour (juce::TextButton::textColourOnId, inset);
    setColour (juce::BubbleComponent::backgroundColourId, panel);
    setColour (juce::BubbleComponent::outlineColourId, cyan.withAlpha (0.6f));
    setColour (juce::TooltipWindow::textColourId, text);
}

void EaroLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.f);
    const float rad = juce::jmin (r.getWidth(), r.getHeight()) / 2.f;
    const auto c = r.getCentre();
    const float ang = a0 + pos * (a1 - a0);
    juce::Path track, val;
    track.addCentredArc (c.x, c.y, rad, rad, 0.f, a0, a1, true);
    val.addCentredArc (c.x, c.y, rad, rad, 0.f, a0, ang, true);

    g.setColour (border.withAlpha (0.55f));
    g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (pos > 0.f)
    {
        g.setColour (cyan.withAlpha (0.10f)); g.strokePath (val, juce::PathStrokeType (13.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (cyan.withAlpha (0.22f)); g.strokePath (val, juce::PathStrokeType (8.f,  juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (cyan);                   g.strokePath (val, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    const float ir = rad * 0.68f;
    g.setGradientFill (juce::ColourGradient (panel.brighter (0.35f), c.x, c.y - ir, inset, c.x, c.y + ir, false));
    g.fillEllipse (c.x - ir, c.y - ir, ir * 2, ir * 2);
    g.setColour (border); g.drawEllipse (c.x - ir, c.y - ir, ir * 2, ir * 2, 1.f);
    juce::Path ptr; ptr.addRoundedRectangle (-1.5f, -ir + 3.f, 3.f, ir * 0.38f, 1.5f);
    g.setColour (text); g.fillPath (ptr, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
}

void EaroLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (3.f);
    const bool primary = b.getProperties()["primary"];
    const bool recording = b.getProperties()["recording"];
    const float dis = b.isEnabled() ? 1.f : 0.45f;
    if (primary)
    {
        const float pulse = recording ? 0.5f + 0.5f * std::sin ((float) juce::Time::getMillisecondCounter() * 0.008f) : 0.f;
        for (int i = 4; i >= 1; --i)
        { g.setColour (cyan.withAlpha ((over ? 0.12f : 0.08f) + 0.10f * pulse)); g.fillRoundedRectangle (r.expanded ((float) i * 1.6f), 12.f + (float) i * 1.6f); }
        g.setColour (down ? cyan.darker (0.3f) : cyan.interpolatedWith (text, 0.25f * pulse));
        g.fillRoundedRectangle (r, 12.f);
    }
    else
    {
        g.setGradientFill (juce::ColourGradient (panel.brighter (down ? 0.3f : (over ? 0.2f : 0.1f)).withMultipliedAlpha (dis), r.getX(), r.getY(),
                                                 inset.withMultipliedAlpha (dis), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 12.f);
        g.setColour ((over && b.isEnabled() ? cyan.withAlpha (0.7f) : border).withMultipliedAlpha (dis));
        g.drawRoundedRectangle (r, 12.f, 1.2f);
    }
}

void EaroLook::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool primary = b.getProperties()["primary"];
    auto r = b.getLocalBounds().reduced (10, 4);
    auto icon = r.removeFromLeft (18).toFloat().withSizeKeepingCentre (11.f, 11.f);
    g.setColour ((primary ? inset : text).withMultipliedAlpha (b.isEnabled() ? 1.f : 0.45f));
    const auto name = b.getButtonText();
    if (name == "CAPTURE")          g.fillEllipse (icon);
    else if (name == "STOP")        g.fillRoundedRectangle (icon.reduced (0.5f), 2.f);
    else if (name == "DRAG TO DAW")
    {
        const float cx = icon.getCentreX();
        g.drawLine (cx, icon.getY(), cx, icon.getBottom() - 4.f, 1.5f);
        juce::Path head; head.startNewSubPath (cx - 3.5f, icon.getBottom() - 7.f); head.lineTo (cx, icon.getBottom() - 3.f); head.lineTo (cx + 3.5f, icon.getBottom() - 7.f);
        g.strokePath (head, juce::PathStrokeType (1.5f));
        g.drawLine (icon.getX(), icon.getBottom(), icon.getRight(), icon.getBottom(), 1.5f);
    }
    else
    {
        juce::Path t; t.addTriangle (icon.getX() + 1.f, icon.getY(), icon.getX() + 1.f, icon.getBottom(), icon.getRight(), icon.getCentreY());
        g.strokePath (t, juce::PathStrokeType (1.4f));
    }
    g.setFont (ui (12.f, true, 0.10f));
    const auto label = (name == "PLAY WORD" || name == "DRAG TO DAW") ? name.replace (" ", "\n") : name;
    g.drawFittedText (label, r, juce::Justification::centred, 2);
}

void EaroLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    // same switch as in Backverb: pill with ON / OFF inside and a round knob
    const auto r = b.getLocalBounds().toFloat().withSizeKeepingCentre (44.f, 24.f).reduced (1.f);
    const bool on = b.getToggleState();
    const float h = r.getHeight();

    g.setColour (on ? cyan : inset);
    g.fillRoundedRectangle (r, h * 0.5f);
    g.setColour (on ? cyan : (over ? cyan : border));
    g.drawRoundedRectangle (r.reduced (0.5f), h * 0.5f, 1.0f);

    const float k = h - 5.0f;
    const float kx = on ? r.getRight() - k - 2.5f : r.getX() + 2.5f;
    g.setGradientFill (juce::ColourGradient (on ? juce::Colour (0xffffffff) : dim, 0, r.getY(),
                                             on ? juce::Colour (0xffe6f7ff) : dim, 0, r.getBottom(), false));
    g.fillEllipse (kx, r.getY() + 2.5f, k, k);

    g.setFont (ui (h * 0.40f, true, 0.1f));
    g.setColour (on ? inset : dim);
    const auto tr = on ? r.withTrimmedRight (k + 3.0f) : r.withTrimmedLeft (k + 3.0f);
    g.drawText (on ? "ON" : "OFF", tr, juce::Justification::centred, false);
}

void EaroLook::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0.f, 0.f, (float) w, (float) h).reduced (0.5f);
    g.setColour (inset); g.fillRoundedRectangle (r, 8.f);
    g.setColour (box.isPopupActive() ? cyan.withAlpha (0.7f) : border); g.drawRoundedRectangle (r, 8.f, 1.f);
    const float cx = (float) w - 15.f, cy = (float) h * 0.5f;
    juce::Path a; a.startNewSubPath (cx - 4.f, cy - 2.f); a.lineTo (cx, cy + 2.f); a.lineTo (cx + 4.f, cy - 2.f);
    g.setColour (cyan); g.strokePath (a, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void SegSwitch::paint (juce::Graphics& g)
{
    using namespace earo;
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (inset); g.fillRoundedRectangle (r, 8.f);
    g.setColour (border); g.drawRoundedRectangle (r, 8.f, 1.f);
    const int n = juce::jmax (1, labels.size());
    const float w = r.getWidth() / (float) n;
    auto act = juce::Rectangle<float> (r.getX() + w * (float) index, r.getY(), w, r.getHeight()).reduced (2.f);
    g.setColour (cyan.withAlpha (0.25f)); g.fillRoundedRectangle (act.expanded (1.5f), 7.f);
    g.setColour (cyan); g.fillRoundedRectangle (act, 6.f);
    g.setFont (ui (8.5f, true, 0.06f));
    for (int i = 0; i < n; ++i)
    {
        g.setColour (i == index ? bg : dim);
        g.drawText (labels[i], juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).toNearestInt(), juce::Justification::centred);
    }
}

void SegSwitch::mouseUp (const juce::MouseEvent& ev)
{
    if (! isEnabled() || ! getLocalBounds().contains (ev.getPosition())) return;
    const int n = juce::jmax (1, labels.size());
    attach.setValueAsCompleteGesture ((float) juce::jlimit (0, n - 1, ev.x * n / juce::jmax (1, getWidth())));
}

void ModeSwitch::paintButton (juce::Graphics& g, bool over, bool)
{
    using namespace earo;
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool build = getToggleState();
    g.setColour (inset); g.fillRoundedRectangle (r, 8.f);
    g.setColour (over ? cyan.withAlpha (0.7f) : border); g.drawRoundedRectangle (r, 8.f, 1.f);
    auto leftR = r.removeFromLeft (r.getWidth() * 0.5f);
    auto act = (build ? r : leftR).reduced (2.f);
    g.setColour (cyan.withAlpha (0.25f)); g.fillRoundedRectangle (act.expanded (1.5f), 7.f);
    g.setColour (cyan); g.fillRoundedRectangle (act, 6.f);
    g.setFont (ui (9.f, true, 0.10f));
    g.setColour (build ? dim : bg);  g.drawText (this->left, leftR.toNearestInt(), juce::Justification::centred);
    g.setColour (build ? bg : dim);  g.drawText (this->right, r.toNearestInt(), juce::Justification::centred);
}

void ModeSwitch::mouseUp (const juce::MouseEvent& e)
{
    if (isEnabled() && getLocalBounds().contains (e.getPosition()))
        setToggleState (e.x >= getWidth() / 2, juce::sendNotificationSync);   // left half = CLASSIC, right half = BUILD
}

void GearButton::paintButton (juce::Graphics& g, bool over, bool)
{
    auto c = getLocalBounds().toFloat().getCentre();
    g.setColour (over ? earo::text : earo::cyan);
    for (int i = 0; i < 8; ++i)
    { juce::Path t; t.addRoundedRectangle (-1.8f, -9.f, 3.6f, 4.f, 1.f);
      g.fillPath (t, juce::AffineTransform::rotation (i * juce::MathConstants<float>::pi / 4.f).translated (c.x, c.y)); }
    g.drawEllipse (c.x - 6.f, c.y - 6.f, 12.f, 12.f, 2.f);
    g.drawEllipse (c.x - 2.f, c.y - 2.f, 4.f, 4.f, 1.5f);
}

void DragButton::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    auto f = proc.renderToWav();            // exactly what PREVIEW plays, incl. effects
    if (! f.existsAsFile()) return;
    dragging = wasDragged = true;
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { dragging = false; });
}

// ===========================================================================
//  EDITOR
// ===========================================================================
StutterVoxEditor::StutterVoxEditor (StutterVoxProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    capture.getProperties().set ("primary", true);
    capture.onClick  = [this] { resultView = false; proc.toggleCapture(); };
    playWord.onClick = [this] { proc.playWord(); };
    preview.onClick  = [this] { resultView = true; proc.preview(); };
    drag.onClick = [this]
    {   // plain click (no drag) = save the WAV to the desktop as a fallback
        if (drag.takeDragged()) return;
        auto f = proc.renderToWav();
        if (f.existsAsFile())
        {
            auto dst = juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getNonexistentChildFile (f.getFileNameWithoutExtension(), ".wav");
            f.copyFileTo (dst); dst.revealToUser();
        }
    };
    gear.onClick = [this]
    {
        juce::PopupMenu m;
        m.addSectionHeader ("EARO StutterVox V1.0.0");
        m.addItem (1, "CAPTURE: click = start, click again = stop", false);
        m.addItem (9, "DROP: drag an audio file (wav, aiff, flac, mp3, ogg) into the plugin instead of recording", false);
        m.addItem (2, "MIDI: C3 (note 60) = CAPTURE start/stop", false);
        m.addItem (3, "DISPLAY: drag = select range, click = play it", false);
        m.addItem (4, "DISPLAY: Shift = no snap, wheel = zoom, double-click = reset", false);
        m.addItem (5, "PLAY WORD: whole word, no effects", false);
        m.addItem (6, "PREVIEW: original + (stutter + selection + FX) + original", false);
        m.addItem (7, "DRAG TO DAW: drag into the playlist", false);
        m.addItem (8, "BACKVERB: CLASSIC = swell into 1st repeat, BUILD = riser until the vocal line, +WORD = riser through the word", false);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&gear));
    };
    for (auto* b : { (juce::Button*) &capture, (juce::Button*) &playWord, (juce::Button*) &preview, (juce::Button*) &drag, (juce::Button*) &gear })
        addAndMakeVisible (b);
    playWord.setEnabled (false); preview.setEnabled (false); drag.setEnabled (false);

    const char* onIds[] { "CHORUS_ON", "PHONE_ON", "BACKVERB_ON" };
    for (int i = 0; i < 3; ++i)
    {
        addAndMakeVisible (fxOn[i]);
        fxOnA[i] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, onIds[i], fxOn[i]);
    }

    verbMode = std::make_unique<SegSwitch> (*proc.apvts.getParameter ("BACKVERB_MODE"), juce::StringArray { "CLASSIC", "BUILD", "+WORD" });
    addAndMakeVisible (*verbMode);
    verbMode->setTooltip ("CLASSIC: swell into the first repeat. BUILD: riser over all repeats, ends where the vocal line starts. +WORD: the riser also runs over the word and ends where the word ends.");

    addAndMakeVisible (soundMode);
    soundMode.setTooltip ("CURRENT: this plugin's own sound. ORIGINAL: matches the reference tool (131 ms slices, cubic fade, its phone filter).");
    soundModeA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "ORIGINAL_MODE", soundMode);

    repeats.addItemList ({ "2", "4", "8" }, 1);
    rate.addItemList ({ "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 1);
    addAndMakeVisible (repeats); addAndMakeVisible (rate);
    repA  = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "REPEATS", repeats);
    rateA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "RATE", rate);

    setupKnob (fadeIn, "FADE_IN", "FADE IN");  setupKnob (pan, "PAN", "PAN");  setupKnob (output, "OUTPUT", "OUTPUT");
    setupKnob (chorus, "CHORUS", "DEPTH");     setupKnob (chorusMix, "CHORUS_MIX", "MIX");
    setupKnob (phone, "PHONE", "TONE");        setupKnob (phoneMix, "PHONE_MIX", "MIX");
    setupKnob (verb, "BACKVERB", "SIZE");      setupKnob (verbMix, "BACKVERB_MIX", "MIX");

    setSize (622, 720);
    startTimerHz (30);
}

bool StutterVoxEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    if (proc.isRecording())
        return false;
    for (auto& f : files)
        if (earoImport::hasSupportedExtension (juce::File (f)))
            return true;
    return false;
}

void StutterVoxEditor::filesDropped (const juce::StringArray& files, int, int)
{
    dropHover = false;
    repaint();
    for (auto& f : files)
    {
        const juce::File file (f);
        if (! earoImport::hasSupportedExtension (file))
            continue;
        juce::String error;
        if (proc.importAudioFile (file, error))
            resultView = false;                  // show the new word, ready to select
        else
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Earo StutterVox", error);
        return;                                  // only the first usable file
    }
}

StutterVoxEditor::~StutterVoxEditor() { setLookAndFeel (nullptr); }

void StutterVoxEditor::setupKnob (Knob& k, const char* id, const char* label)
{
    k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k.s.setPopupDisplayEnabled (true, true, this);
    k.l.setText (label, juce::dontSendNotification);
    k.l.setJustificationType (juce::Justification::centred);
    k.l.setFont (ui (10.f, true, 0.10f));
    k.l.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (k.s); addAndMakeVisible (k.l);
    k.a = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
}

void StutterVoxEditor::timerCallback()
{
    proc.getScope (scope);
    proc.syncCapture();                          // takes over a finished recording

    const bool rec = proc.isRecording();
    capture.setButtonText (rec ? "STOP" : "CAPTURE");
    capture.getProperties().set ("recording", rec);
    const bool can = proc.hasCapture() && ! rec;
    playWord.setEnabled (can); preview.setEnabled (can); drag.setEnabled (can);

    // waveform of the visible part: only recomputed when the word or the zoom changed
    if (proc.getWordVersion() != peaksVersion) { peaksVersion = proc.getWordVersion(); resultView = false; view0 = 0.0; view1 = 1.0; peaksV0 = -1.0; dragMode = DragMode::none; }
    const int cols = (int) waveInner().getWidth();
    if (can && (view0 != peaksV0 || view1 != peaksV1 || cols != peaksCols || wavePeaks.empty()))
    { proc.getWavePeaks (wavePeaks, view0, view1, cols); peaksV0 = view0; peaksV1 = view1; peaksCols = cols; }

    // edited waveform: re-rendered shortly after any change (like the web app), so the
    // stutter repeats and the reverse backverb swell are visible in the display
    if (can)
    {
        const auto key = proc.getEditKey();
        const auto now = juce::Time::getMillisecondCounter();
        if (key != pendingKey) { pendingKey = key; keyChangedAt = now; }
        if ((key != wetKey || cols != wetCols) && now - keyChangedAt > 120)
        { proc.getWetPeaks (wetPeaks, cols); wetKey = key; wetCols = cols; }
    }
    else wetPeaks.clear();
    if (! can) resultView = false;
    showingWet = can && resultView && dragMode == DragMode::none && (int) wetPeaks.size() == cols;

    if (rec) capture.repaint();
    repaint (waveArea.expanded (2));
    repaint (sourceArea);
    repaint (430, 40, 130, 56);
}

// ---- display: select a range ----------------------------------------------------
double StutterVoxEditor::fracAt (float x) const
{
    const auto wa = waveInner();
    return juce::jlimit (0.0, 1.0, view0 + (double) ((x - wa.getX()) / wa.getWidth()) * (view1 - view0));
}
float StutterVoxEditor::xOf (double frac) const
{
    const auto wa = waveInner();
    return wa.getX() + (float) ((frac - view0) / (view1 - view0)) * wa.getWidth();
}

StutterVoxEditor::DragMode StutterVoxEditor::hitTest (juce::Point<int> pos) const
{
    if (resultView || ! waveArea.contains (pos) || ! proc.hasCapture() || proc.isRecording()) return DragMode::none;
    double a, b; proc.getSelection (a, b);
    const float x = (float) pos.x, xl = xOf (a), xr = xOf (b);
    const bool whole = a <= 0.0005 && b >= 0.9995;
    const bool nearL = std::abs (x - xl) <= 9.f, nearR = std::abs (x - xr) <= 9.f;
    if (nearL && nearR) return x < (xl + xr) * 0.5f ? DragMode::left : DragMode::right;
    if (nearL) return DragMode::left;
    if (nearR) return DragMode::right;
    if (! whole && x > xl && x < xr) return DragMode::move;
    return DragMode::create;
}

void StutterVoxEditor::mouseMove (const juce::MouseEvent& e)
{
    switch (hitTest (e.getPosition()))
    {
        case DragMode::left: case DragMode::right: setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); break;
        case DragMode::move:   setMouseCursor (juce::MouseCursor::DraggingHandCursor); break;
        case DragMode::create: setMouseCursor (juce::MouseCursor::CrosshairCursor); break;
        default:               setMouseCursor (juce::MouseCursor::NormalCursor); break;
    }
}

void StutterVoxEditor::mouseDown (const juce::MouseEvent& e)
{
    if (resultView && waveArea.contains (e.getPosition())) { resultView = false; dragMode = DragMode::none; repaint (waveArea); return; }   // back to choosing the range
    dragMode = hitTest (e.getPosition());
    dragMoved = false;
    if (dragMode == DragMode::none) return;
    proc.getSelection (dragSelA, dragSelB);
    dragAnchor = fracAt ((float) e.x);
}

void StutterVoxEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragMode == DragMode::none) return;
    if (! dragMoved && e.getDistanceFromDragStart() < 3) return;
    dragMoved = true;

    const bool grid = ! e.mods.isShiftDown();                 // Shift = free, no raster
    const double minF = proc.getMinSelection();
    const double f = fracAt ((float) e.x);
    double a = dragSelA, b = dragSelB;
    switch (dragMode)
    {
        case DragMode::create:
        {
            const double p0 = proc.snapPosition (dragAnchor, grid), p1 = proc.snapPosition (f, grid);
            a = juce::jmin (p0, p1); b = juce::jmax (p0, p1);
            break;
        }
        case DragMode::left:  a = juce::jmin (proc.snapPosition (f, grid), dragSelB - minF); break;
        case DragMode::right: b = juce::jmax (proc.snapPosition (f, grid), dragSelA + minF); break;
        case DragMode::move:
        {
            const double len = dragSelB - dragSelA;
            a = juce::jlimit (0.0, 1.0 - len, proc.snapPosition (dragSelA + (f - dragAnchor), grid));
            b = a + len;
            if (b > 1.0) { b = 1.0; a = 1.0 - len; }
            break;
        }
        default: break;
    }
    proc.setSelection (a, b);
    repaint (waveArea);
}

void StutterVoxEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragMode != DragMode::none && ! dragMoved) proc.playSelection();   // simple click = listen to the selection
    dragMode = DragMode::none;
}

void StutterVoxEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (resultView || ! waveArea.contains (e.getPosition()) || ! proc.hasCapture() || proc.isRecording()) return;
    dragMode = DragMode::none;
    proc.stopPlayback();
    proc.setSelection (0.0, 1.0);                              // back to the whole word
    view0 = 0.0; view1 = 1.0;
    repaint (waveArea);
}

void StutterVoxEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (resultView || ! waveArea.contains (e.getPosition()) || ! proc.hasCapture() || proc.isRecording()) return;
    const double span = view1 - view0;
    if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))       // scroll
    {
        const double d = -(std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY) * 0.5 * span;
        view0 = juce::jlimit (0.0, 1.0 - span, view0 + d); view1 = view0 + span;
    }
    else                                                                          // zoom around the mouse
    {
        const double newSpan = juce::jlimit (0.01, 1.0, span * (w.deltaY > 0 ? 0.8 : 1.25));
        const double cf = fracAt ((float) e.x);
        view0 = juce::jlimit (0.0, 1.0 - newSpan, cf - (cf - view0) * (newSpan / span)); view1 = view0 + newSpan;
    }
    repaint (waveArea);
}

// ---------------------------------------------------------------------------
static void glass (juce::Graphics& g, juce::Rectangle<int> r, float corner, float alpha = 0.85f)
{
    g.setColour (panel.withAlpha (alpha)); g.fillRoundedRectangle (r.toFloat(), corner);
    g.setColour (border); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), corner, 1.f);
}

static void sectionLine (juce::Graphics& g, const juce::String& t, int x, int y, int w)
{
    const auto f = ui (12.f, true, 0.14f);
    g.setColour (text); g.setFont (f);
    g.drawText (t, x, y, 140, 16, juce::Justification::centredLeft);
    const float lx = (float) x + textWidth (f, t) + 14.f;
    g.setGradientFill (juce::ColourGradient (dim.withAlpha (0.55f), lx, 0.f, dim.withAlpha (0.12f), (float) (x + w), 0.f, false));
    g.fillRect (lx, (float) y + 8.f, (float) (x + w) - lx, 1.f);
}

void StutterVoxEditor::paint (juce::Graphics& g)
{
    earoFrame::draw (g, getLocalBounds().toFloat());
    const auto cardR = getLocalBounds().toFloat().reduced ((float) earoFrame::margin);
    {
        juce::Path cp; cp.addRoundedRectangle (cardR, 26.f);
        g.saveState();
        g.reduceClipRegion (cp);
        g.setGradientFill (juce::ColourGradient (cyan.withAlpha (0.f), 0.f, cardR.getBottom() - 110.f, cyan.withAlpha (0.13f), 0.f, cardR.getBottom(), false));
        g.fillRect (cardR.withTop (cardR.getBottom() - 110.f));
        g.restoreState();
    }


    // ---- header: logo bars + title -----------------------------------------
    const float bars[] { 0.6f, 1.f, 0.75f, 0.45f };
    for (int i = 0; i < 4; ++i)
    {
        const float h = 36.f * bars[i], x = 45.f + (float) i * 9.f, y = 86.f - h;
        g.setColour (cyan.withAlpha (0.18f)); g.fillRoundedRectangle (x - 2.f, y - 2.f, 10.f, h + 4.f, 5.f);
        g.setColour (cyan);                   g.fillRoundedRectangle (x, y, 6.f, h, 3.f);
    }
    g.setColour (text); g.setFont (ui (30.f, true, 0.20f));
    g.drawText ("EARO", 86, 46, 240, 34, juce::Justification::centredLeft);
    g.setColour (cyan); g.setFont (ui (9.5f, false, 0.20f));
    g.drawText (juce::String ("STUTTERVOX ") + juce::String::fromUTF8 ("\xc2\xb7") + " SIMPLE TOOLS. HIGHER IDEAS.", 87, 78, 340, 14, juce::Justification::centredLeft);

    g.setColour (text); g.setFont (ui (8.5f, true, 0.12f));
    g.drawText ("BPM", 436, 46, 50, 12, juce::Justification::centred);
    g.drawText ("TIME SIG", 482, 46, 80, 12, juce::Justification::centred);
    glass (g, { 436, 63, 50, 22 }, 11.f); glass (g, { 497, 63, 50, 22 }, 11.f);
    g.setColour (text);
    g.setFont (juce::Font (juce::Font::getDefaultMonospacedFontName(), 12.f, juce::Font::bold));
    g.drawText (juce::String (juce::roundToInt (proc.getBpm())), 436, 63, 50, 22, juce::Justification::centred);
    g.drawText (juce::String (proc.getTimeSigNum()) + "/" + juce::String (proc.getTimeSigDen()), 497, 63, 50, 22, juce::Justification::centred);

    // ---- source pill --------------------------------------------------------
    g.setColour (text); g.setFont (ui (9.5f, true, 0.12f));
    g.drawText ("SOURCE", 45, sourceArea.getY(), 56, sourceArea.getHeight(), juce::Justification::centredLeft);
    const auto label = proc.getSourceLabel();
    const auto pf = juce::Font (juce::Font::getDefaultMonospacedFontName(), 10.5f, juce::Font::bold);
    g.setFont (pf);
    const int pw = juce::jmin (470, (int) textWidth (pf, label) + 30);
    auto pill = sourceArea.withX (100).withWidth (pw).reduced (0, 2);
    glass (g, pill, pill.getHeight() / 2.f);
    g.setColour (text); g.drawText (label, pill, juce::Justification::centred);

    // ---- waveform -----------------------------------------------------------
    glass (g, waveArea, 18.f);
    {
        const auto wa = waveInner();
        const int cols = (int) wa.getWidth();
        const float cy = wa.getCentreY(), maxH = wa.getHeight() * 0.95f;
        const bool showWet  = showingWet && (int) wetPeaks.size() == cols;   // edited result (mouse away from the display)
        const bool showWord = ! showWet && proc.hasCapture() && ! proc.isRecording() && (int) wavePeaks.size() == cols;

        if (! proc.hasCapture() && ! proc.isRecording())
        {
            // empty state: soft ribbons + glowing waveform icon
            for (int k = 0; k < 3; ++k)
            {
                juce::Path rb;
                for (float px = 0.f; px <= wa.getWidth(); px += 4.f)
                {
                    const float u = px / wa.getWidth();
                    const float yy = cy + 12.f + (12.f - 2.5f * (float) k) * std::sin (u * 9.4f + (float) k * 1.1f) * std::sin (u * juce::MathConstants<float>::pi);
                    if (px == 0.f) rb.startNewSubPath (wa.getX() + px, yy); else rb.lineTo (wa.getX() + px, yy);
                }
                g.setColour (cyan.withAlpha (0.10f + 0.05f * (float) (2 - k))); g.strokePath (rb, juce::PathStrokeType (1.2f));
            }
            const float ics[] { 7, 14, 21, 28, 21, 14, 7 };
            const float ix = wa.getCentreX() - 27.f, iy = wa.getY() + wa.getHeight() * 0.36f;
            g.setColour (cyan.withAlpha (0.07f)); g.fillEllipse (wa.getCentreX() - 46.f, iy - 30.f, 92.f, 60.f);
            for (int i = 0; i < 7; ++i)
            { g.setColour (cyan); g.fillRoundedRectangle (ix + (float) i * 9.f, iy - ics[i] * 0.5f, 3.f, ics[i], 1.5f); }
        }

        for (int x = 0; x < cols; ++x)
        {
            float v = 0.f;
            if (showWet)
                v = std::pow (wetPeaks[(size_t) x], 0.8f);
            else if (showWord)
                v = std::pow (wavePeaks[(size_t) x], 0.8f);
            else if (! scope.empty())
            {
                const size_t per = juce::jmax ((size_t) 1, scope.size() / (size_t) cols);
                for (size_t i = (size_t) x * per; i < (size_t) (x + 1) * per && i < scope.size(); ++i) v = juce::jmax (v, std::abs (scope[i]));
                v = juce::jmin (1.f, v * 1.2f);
            }
            if (v < 0.004f) continue;
            const float h = juce::jmax (1.f, v * maxH), px = wa.getX() + (float) x;
            g.setColour (cyan.withAlpha (0.20f)); g.fillRoundedRectangle (px - 1.f, cy - h / 2.f - 2.f, 3.f, h + 4.f, 1.5f);
            g.setColour (cyan);                   g.fillRect (px, cy - h / 2.f, 1.f, h);
        }

        if (showWord)
        {
            // selection: everything outside is dimmed, the handles sit on both edges
            double sa, sb; proc.getSelection (sa, sb);
            const float xl = juce::jlimit (wa.getX(), wa.getRight(), xOf (sa)), xr = juce::jlimit (wa.getX(), wa.getRight(), xOf (sb));
            const auto inner = waveArea.toFloat().reduced (1.f);
            g.setColour (bg.withAlpha (0.62f));
            if (xl > inner.getX())     g.fillRoundedRectangle (inner.getX(), inner.getY(), xl - inner.getX(), inner.getHeight(), 17.f);
            if (xr < inner.getRight()) g.fillRoundedRectangle (xr, inner.getY(), inner.getRight() - xr, inner.getHeight(), 17.f);
            g.setColour (cyan.withAlpha (0.06f)); g.fillRect (xl, inner.getY(), xr - xl, inner.getHeight());

            auto handle = [&] (float x, bool visible)
            {
                if (! visible) return;
                g.setColour (text.withAlpha (0.9f)); g.fillRect (x - 1.f, wa.getY(), 2.f, wa.getHeight());
                const auto grip = juce::Rectangle<float> (11.f, 38.f).withCentre ({ x, cy });
                g.setColour (cyan.withAlpha (0.25f)); g.fillRoundedRectangle (grip.expanded (2.f), 6.f);
                g.setColour (text); g.fillRoundedRectangle (grip, 4.f);
                g.setColour (inset.withAlpha (0.75f));
                g.fillRect (x - 2.f, cy - 9.f, 1.2f, 18.f); g.fillRect (x + 0.8f, cy - 9.f, 1.2f, 18.f);
            };
            handle (xl, xOf (sa) >= wa.getX() - 1.f);
            handle (xr, xOf (sb) <= wa.getRight() + 1.f);

            // playhead
            const double ph = proc.getPlayhead();
            if (ph >= view0 && ph <= view1)
            {
                const float px = xOf (ph);
                g.setColour (cyan.withAlpha (0.25f)); g.fillRect (px - 2.f, wa.getY(), 4.f, wa.getHeight());
                g.setColour (text);                   g.fillRect (px - 0.75f, wa.getY(), 1.5f, wa.getHeight());
            }
        }

        // ---- status chip (top-left), time pill (top-centre), peak / time (top-right) ----
        const bool can  = proc.hasCapture() && ! proc.isRecording();
        const bool rec  = proc.isRecording();
        const bool pend = can && proc.getEditKey() != wetKey;
        juce::String chip = rec ? "LISTENING" : ! proc.hasCapture() ? "NO CAPTURE" : proc.isPlaying() ? "PLAYING" : pend ? "RENDERING" : "READY";
        const auto dot = rec ? recordingAccent : ! proc.hasCapture() ? dim : cyan;
        {
            const auto cf = ui (9.f, true, 0.14f);
            const auto cb = juce::Rectangle<float> ((float) waveArea.getX() + 14.f, (float) waveArea.getY() + 9.f, textWidth (cf, chip) + 30.f, 17.f);
            g.setColour (text.withAlpha (0.06f)); g.fillRoundedRectangle (cb, 8.5f);
            g.setColour (border); g.drawRoundedRectangle (cb.reduced (0.5f), 8.5f, 1.f);
            g.setColour (dot); g.fillEllipse (cb.getX() + 8.f, cb.getCentreY() - 2.5f, 5.f, 5.f);
            g.setColour (text.withAlpha (0.85f)); g.setFont (cf);
            g.drawText (chip, cb.withTrimmedLeft (18.f), juce::Justification::centredLeft);
        }
        auto fmt = [] (double sec) { return juce::String::formatted ("%d:%05.2f", (int) (sec / 60.0), std::fmod (sec, 60.0)); };
        const auto topRight = waveArea.reduced (16, 9).withHeight (17);
        if (showWet)
        {
            g.setColour (dim); g.setFont (ui (9.f, true, 0.14f));
            g.drawText ("CLICK TO CHANGE SELECTION", waveArea.reduced (16, 9).withHeight (17), juce::Justification::centred);
            const double total = proc.getWetSeconds();
            const float lx = wa.getX() + (float) proc.getWetLanding() * wa.getWidth();
            g.setColour (cyan.withAlpha (0.08f)); g.fillRect (lx, wa.getY(), wa.getRight() - lx, wa.getHeight());
            g.setColour (text);   g.fillRect (lx - 1.f, wa.getY(), 2.f, wa.getHeight());
            g.setColour (dim); g.setFont (ui (9.f, true, 0.14f));
            g.drawText (fmt (proc.isPreviewPlaying() ? proc.getPlayTime() : 0.0) + " / " + fmt (total), topRight, juce::Justification::centredRight);
            if (proc.isPreviewPlaying() && total > 0.0)
            {
                const float px = wa.getX() + (float) juce::jlimit (0.0, 1.0, proc.getPlayTime() / total) * wa.getWidth();
                g.setColour (cyan.withAlpha (0.25f)); g.fillRect (px - 2.f, wa.getY(), 4.f, wa.getHeight());
                g.setColour (text);                   g.fillRect (px - 0.75f, wa.getY(), 1.5f, wa.getHeight());
            }
        }
        else if (can)
        {
            double sa, sb; proc.getSelection (sa, sb);
            const double ws = proc.getWordSeconds();
            const bool whole = sa <= 0.0005 && sb >= 0.9995;
            const auto label = juce::String (whole ? "Whole sound  " : "Selection  ") + juce::String (sa * ws, 2) + " - " + juce::String (sb * ws, 2)
                               + " s  (" + juce::String ((sb - sa) * ws, 2) + " s)";
            const auto pf = ui (9.5f, false, 0.05f);
            const auto pb = juce::Rectangle<float> (0.f, (float) waveArea.getY() + 9.f, textWidth (pf, label) + 26.f, 17.f).withCentre ({ (float) waveArea.getCentreX(), (float) waveArea.getY() + 17.5f });
            g.setColour (inset); g.fillRoundedRectangle (pb, 8.5f);
            g.setColour (border); g.drawRoundedRectangle (pb.reduced (0.5f), 8.5f, 1.f);
            g.setColour (text); g.setFont (pf); g.drawText (label, pb, juce::Justification::centred);
            if (proc.getWetSeconds() > 0.0 && wetKey.isNotEmpty())
            { g.setColour (dim); g.setFont (ui (9.f, true, 0.14f)); g.drawText ("PEAK " + juce::String (proc.getWetPeakDb(), 1) + " dB", topRight, juce::Justification::centredRight); }
        }
        else if (! proc.hasCapture())
        {
            juce::AttributedString as;
            as.setJustification (juce::Justification::centred);
            as.append ("Press ", ui (11.f, false, 0.04f), dim);
            as.append ("CAPTURE", ui (11.f, true, 0.04f), highlight);
            as.append (", play the sound - or drop an audio file here", ui (11.f, false, 0.04f), dim);
            as.draw (g, waveArea.reduced (14, 10).removeFromBottom (22).toFloat());
        }
    }

    if (dropHover)
    {
        const auto wr = waveArea.toFloat();
        g.setColour (bg.withAlpha (0.78f));  g.fillRoundedRectangle (wr, 18.f);
        g.setColour (cyan);                  g.drawRoundedRectangle (wr.reduced (1.5f), 18.f, 2.f);
        g.setColour (text); g.setFont (ui (13.f, true, 0.12f));
        g.drawText ("DROP AUDIO FILE", waveArea, juce::Justification::centred);
    }

    // ---- STUTTER section ----------------------------------------------------
    sectionLine (g, "STUTTER", 45, 369, 380);
    g.setColour (text); g.setFont (ui (10.f, true, 0.12f));
    g.drawText ("REPEATS", 45, 413, 86, 16, juce::Justification::centred);
    g.drawText ("RATE", 142, 413, 86, 16, juce::Justification::centred);
    g.setColour (border); g.fillRect (243, 408, 1, 62);

    // ---- EFFECTS section ----------------------------------------------------
    sectionLine (g, "EFFECTS", 45, 497, 530);
    const char* titles[] { "CHORUS", "PHONE", "BACKVERB" };
    for (int i = 0; i < 3; ++i)
    {
        glass (g, fxCards[i], 14.f, 0.7f);
        g.setColour (text); g.setFont (ui (12.f, true, 0.10f));
        g.drawText (titles[i], fxCards[i].getX() + 12, fxCards[i].getY() + 10, 110, 18, juce::Justification::centredLeft);
    }

    // ---- footer ---------------------------------------------------------------
    g.setColour (dim.withAlpha (0.8f)); g.setFont (ui (8.5f, false, 0.14f));
    g.drawText ("V1.0.0", 45, 657, 80, 14, juce::Justification::centredLeft);
    g.drawText ("AUDIO MOVES DIFFERENT HERE.", 0, 657, getWidth(), 14, juce::Justification::centred);
}

void StutterVoxEditor::resized()
{
    gear.setBounds (554, 61, 26, 26);
    sourceArea = { 45, 106, 530, 24 };
    waveArea   = { 46, 142, 529, 143 };

    juce::Button* row[] { &capture, &playWord, &preview, &drag };
    for (int i = 0; i < 4; ++i) row[i]->setBounds (45 + i * 135, 300, 127, 53);

    repeats.setBounds (45, 436, 86, 26);
    rate.setBounds (142, 436, 86, 26);

    auto place = [] (Knob& k, int x, int y, int size)
    { k.s.setBounds (x, y, size, size); k.l.setBounds (x - 14, y + size + 1, size + 28, 16); };
    place (fadeIn, 278, 396, 66); place (pan, 383, 396, 66); place (output, 491, 396, 66);

    const int cw = (530 - 16) / 3;
    Knob* mainK[] { &chorus, &phone, &verb };
    Knob* mixK[]  { &chorusMix, &phoneMix, &verbMix };
    for (int i = 0; i < 3; ++i)
    {
        fxCards[i] = { 45 + i * (cw + 8), 523, cw, 124 };
        fxOn[i].setBounds (fxCards[i].getRight() - 54, fxCards[i].getY() + 8, 44, 24);
        place (*mainK[i], fxCards[i].getX() + 21, 572, 54);
        place (*mixK[i],  fxCards[i].getRight() - 75, 572, 54);
    }
    soundMode.setBounds (445, 361, 130, 18);
    verbMode->setBounds (fxCards[2].getX() + 12, fxCards[2].getY() + 31, fxCards[2].getWidth() - 24, 18);
}
