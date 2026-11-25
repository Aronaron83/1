# Earo StutterVox (VST3 / Standalone)

Vocal-Stutter-Plugin für FL Studio. Simple tools. Higher ideas.

## Fertige .vst3 bekommen (ohne eigenen Compiler)
1. Neues GitHub-Repository anlegen und den Inhalt dieser ZIP hochladen.
2. Reiter **Actions** öffnen – der Build startet automatisch (ca. 10 Min.).
3. Artefakt **Earo-StutterVox-VST3** herunterladen und entpacken.
4. Ordner `Earo StutterVox.vst3` nach `C:\Program Files\Common Files\VST3\` kopieren.
5. FL Studio: Options › Manage plugins › Find plugins. Danach auf einen Mixer-Insert laden.

## Lokal bauen (Windows, Visual Studio 2022 + CMake)
    cmake -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release

## Bedienung (V1.0.0)
1. Plugin auf einen Mixer-Insert laden, in dem die Spur läuft, und in FL Studio **Play** drücken.
2. **CAPTURE** klicken: nimmt die Spur auf (Button zeigt STOP). Nochmal klicken: Aufnahme ist beendet.
   Stille am Anfang/Ende wird abgeschnitten, die Waveform zeigt das aufgenommene Wort. (MIDI-Note C3 = Capture an/aus)
3. **Bereich wählen** (im Display):
   - Ziehen = Bereich aufziehen; Griffe links/rechts verschieben Start/Ende; in der Mitte ziehen verschiebt den ganzen Bereich.
   - Einrasten am Raster der gewählten Rate und am nächsten Nulldurchgang (kein Knacken). **Shift** = ohne Raster.
   - Klick = Bereich anhören. Doppelklick = ganzes Wort + Zoom zurücksetzen. Mausrad = Zoom, Shift+Mausrad = scrollen.
4. **PLAY WORD**: spielt das ganze Wort einmal, ohne Stutter und ohne Effekte.
5. **PREVIEW**: Original vor dem Bereich + (Stutter des Bereichs + Bereich + Effekte) + Original nach dem Bereich.
   Stutter = Anfang des Bereichs (Länge = Rate) x Repeats.
6. **DRAG TO DAW**: Knopf gedrückt halten und in die Playlist ziehen. Die WAV enthält exakt das, was PREVIEW spielt
   (Klick ohne Ziehen = WAV auf den Desktop speichern). Länge auf ganze Takte aufgerundet.
- Die Auswahl wird mit dem FL-Projekt gespeichert; eine neue Aufnahme wählt wieder das ganze Wort.
- Backverb ist ein echter Rückwärts-Hall: er baut sich vor dem bearbeiteten Teil auf. Die Datei beginnt dafür ggf. 1-2 Beats früher.
- **BACKVERB-Schalter (CLASSIC | BUILD | +WORD)** in der BACKVERB-Karte:
  - CLASSIC (Standard, wie bisher): Der Rückwärts-Hall entsteht nur aus dem ersten Stutter-Slice und endet am Ende des ersten Repeats.
  - BUILD: Der Riser entsteht aus allen Stutter-Repeats, läuft parallel zu ihnen, steigt an und endet genau dort, wo die echte Vocal-Line (der Bereich) einsetzt. Die Stutter liegen unverändert darüber.
  - +WORD: wie BUILD, aber der Riser läuft auch über das Wort und endet erst am Ende des Wortes. Das Wort selbst spielt trocken obendrauf.
- **Schalter CURRENT | ORIGINAL** in der STUTTER-Zeile (Standard: CURRENT = wie bisher). ORIGINAL gleicht den Klang an das Referenz-Tool an (aus zwei Renderings gemessen):
  - Slice höchstens 131 ms: bei 1/8 entsteht in jedem Slot eine Lücke, bei 1/16 füllt der Slice den Slot.
  - Fade-In kubisch: Gain = (1 − Fade + Fade·p)³ (Referenz ≈ Fade 60 %).
  - Phone pro Slice vor Fade und Pan (Bandpass ca. 750 Hz–2,2 kHz mit Sättigung), harter Pan ohne +3-dB-Anhebung.
- Standardwerte der Effekte: Schalter aus, CHORUS Depth / PHONE Tone / BACKVERB Size = 50 %.
- Zahnrad: Info-Menü. Kippschalter über CHORUS / PHONE / BACKVERB schalten den Effekt ein/aus.
- Falls Preview bei gestoppter Wiedergabe nichts abspielt: in FL Studio "Smart disable" für den Insert ausschalten.
