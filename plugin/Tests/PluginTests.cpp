// SPDX-License-Identifier: GPL-3.0-only
// Headless checks of the plugin processor: note playback, parameter changes,
// state round-trip, odd host sample rates/block sizes and multiple instances.
#include <cstdio>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

namespace
{
    int failures = 0;
    void check (bool ok, const char* what)
    {
        std::printf ("%s %s\n", ok ? "  ok  " : "  FAIL", what);
        if (! ok) ++failures;
    }

    float renderPeak (DrumSynthProcessor& p, int note, double sr, int block, int totalSamples, bool withNote = true)
    {
        juce::AudioBuffer<float> buf (4, block);
        float peak = 0.f;
        for (int done = 0; done < totalSamples; done += block)
        {
            juce::MidiBuffer midi;
            if (withNote && done == 0)
                midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 110), 3);
            buf.clear();
            p.processBlock (buf, midi);
            for (int c = 0; c < buf.getNumChannels(); ++c)
                for (int i = 0; i < block; ++i)
                {
                    const float v = buf.getSample (c, i);
                    if (std::isnan (v) || std::isinf (v)) return -1.f;
                    peak = juce::jmax (peak, std::abs (v));
                }
        }
        juce::ignoreUnused (sr);
        return peak;
    }

    void setParam (DrumSynthProcessor& p, const char* id, float normalised)
    {
        if (auto* param = p.apvts.getParameter (id))
            param->setValueNotifyingHost (normalised);
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    // --snapshot <file.png> [tab]: render the editor to an image (needs a display)
    if (argc >= 3 && juce::String (argv[1]) == "--snapshot")
    {
        DrumSynthProcessor p;
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setVisible (true);
        if (argc >= 4)
            if (auto* tab = dynamic_cast<juce::Button*> (ed->getChildComponent (juce::String (argv[3]).getIntValue())))
                tab->triggerClick();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.f);
        juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (img, os);
        return 0;
    }

    std::printf ("note playback at several host rates / block sizes\n");
    for (double sr : { 44100.0, 48000.0, 96000.0, 22050.0 })
        for (int block : { 1, 37, 512 })
        {
            DrumSynthProcessor p;
            p.setPlayConfigDetails (0, 4, sr, block);
            p.prepareToPlay (sr, block);
            const float silent = renderPeak (p, 36, sr, block, (int) sr / 4, false);
            const float kick   = renderPeak (p, 36, sr, block, (int) sr / 2);
            const float hat    = renderPeak (p, 42, sr, block, (int) sr / 2);
            char msg[160];
            std::snprintf (msg, sizeof msg, "sr %6.0f block %3d: silence %.4f kick %.3f hat %.3f", sr, block, silent, kick, hat);
            check (silent >= 0.f && silent < 1e-4f && kick > 0.05f && hat > 0.02f, msg);
        }

    std::printf ("all seven voices sound\n");
    {
        DrumSynthProcessor p;
        p.setPlayConfigDetails (0, 4, 48000.0, 256);
        p.prepareToPlay (48000.0, 256);
        setParam (p, "note_map", 1.f); // C1 upward
        for (int v = 0; v < DrumSynthProcessor::numVoices; ++v)
        {
            const float pk = renderPeak (p, 36 + v, 48000.0, 256, 24000);
            check (pk > 0.01f, DrumSynthProcessor::voiceNames[v]);
        }
    }

    std::printf ("oversampling\n");
    {
        DrumSynthProcessor off, x2, x4;
        for (auto* p : { &off, &x2, &x4 }) { p->setPlayConfigDetails (0, 4, 48000.0, 256); p->prepareToPlay (48000.0, 256); }
        setParam (x2, "oversampling", 0.5f);
        setParam (x4, "oversampling", 1.f);
        const float k0 = renderPeak (off, 36, 48000.0, 256, 24000);
        const float k2 = renderPeak (x2, 36, 48000.0, 256, 24000);
        const float k4 = renderPeak (x4, 36, 48000.0, 256, 24000);
        const float h4 = renderPeak (x4, 42, 48000.0, 256, 24000);
        char msg[160];
        std::snprintf (msg, sizeof msg, "kick peak off %.3f / 2x %.3f / 4x %.3f, hat 4x %.3f", k0, k2, k4, h4);
        check (k0 > 0.05f && std::abs (k2 - k0) < 0.1f * k0 && std::abs (k4 - k0) < 0.1f * k0 && h4 > 0.01f, msg);
        juce::MemoryBlock mb;
        x4.getStateInformation (mb);
        DrumSynthProcessor r;
        r.setStateInformation (mb.getData(), (int) mb.getSize());
        check (r.apvts.getParameter ("oversampling")->getValue() > 0.99f, "oversampling setting is saved");
    }

    std::printf ("analog character and variance\n");
    {
        DrumSynthProcessor off, an;
        for (auto* p : { &off, &an }) { p->setPlayConfigDetails (0, 4, 48000.0, 256); p->prepareToPlay (48000.0, 256); }
        setParam (an, "character", 1.f);
        setParam (an, "variance", 1.f);
        float lo = 1e9f, hi = 0.f, k0 = 0.f;
        for (int k = 0; k < 6; ++k)
        {
            k0 = renderPeak (off, 38, 48000.0, 256, 12000);
            const float pk = renderPeak (an, 38, 48000.0, 256, 12000);
            lo = juce::jmin (lo, pk); hi = juce::jmax (hi, pk);
        }
        char msg[160];
        std::snprintf (msg, sizeof msg, "snare peak off %.3f, analog %.3f..%.3f", k0, lo, hi);
        check (lo > 0.5f * k0 && hi < 1.5f * k0 && hi > lo, msg);
        juce::MemoryBlock mb;
        an.getStateInformation (mb);
        DrumSynthProcessor r;
        r.setStateInformation (mb.getData(), (int) mb.getSize());
        check (r.apvts.getParameter ("character")->getValue() > 0.99f && r.apvts.getParameter ("variance")->getValue() > 0.99f,
               "character and variance are saved");
    }

    std::printf ("parameters reach the engine\n");
    {
        DrumSynthProcessor a, b;
        for (auto* p : { &a, &b }) { p->setPlayConfigDetails (0, 4, 48000.0, 256); p->prepareToPlay (48000.0, 256); }
        setParam (b, "p_vol1", 0.f);
        const float pa = renderPeak (a, 36, 48000.0, 256, 24000);
        const float pb = renderPeak (b, 36, 48000.0, 256, 24000);
        check (pa > 0.05f && pb < pa * 0.05f, "Drum 1 volume 0 silences the kick");
        setParam (a, "level_1", 0.f);
        renderPeak (a, 36, 48000.0, 256, 4800, false); // the firmware smooths fader moves
        const float pf = renderPeak (a, 36, 48000.0, 256, 24000);
        std::printf ("   fader-0 peak %.5f (param %p)\n", pf, (void*) a.apvts.getParameter ("level_1"));
        check (pf < 1e-3f, "Drum 1 level fader 0 silences the kick");
    }

    std::printf ("state round-trip\n");
    {
        DrumSynthProcessor a;
        setParam (a, "p_filter_freq_1", 0.25f);
        setParam (a, "p_wave_lfo3", 0.6f);
        juce::MemoryBlock mb;
        a.getStateInformation (mb);
        DrumSynthProcessor b;
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        bool same = true;
        for (auto* prm : a.getParameters())
        {
            auto* ra = dynamic_cast<juce::RangedAudioParameter*> (prm);
            auto* rb = dynamic_cast<juce::RangedAudioParameter*> (b.apvts.getParameter (ra->paramID));
            const bool eq = rb != nullptr && std::abs (ra->getValue() - rb->getValue()) < 1e-6f;
            if (! eq) std::printf ("   differs: %s %f %f\n", ra->paramID.toRawUTF8(), ra->getValue(), rb ? rb->getValue() : -1.f);
            same = same && eq;
        }
        check (same, "all parameters restored");
    }

    std::printf ("independent instances\n");
    {
        // Interleave a busy instance with a quiet one; the quiet one must stay silent.
        DrumSynthProcessor busy, quiet;
        for (auto* p : { &busy, &quiet }) { p->setPlayConfigDetails (0, 4, 44100.0, 128); p->prepareToPlay (44100.0, 128); }
        juce::AudioBuffer<float> b1 (4, 128), b2 (4, 128);
        float quietPeak = 0.f, busyPeak = 0.f;
        for (int i = 0; i < 400; ++i)
        {
            juce::MidiBuffer m1, m2;
            if (i % 10 == 0) m1.addEvent (juce::MidiMessage::noteOn (1, 38, (juce::uint8) 120), 0);
            b1.clear(); b2.clear();
            busy.processBlock (b1, m1);
            quiet.processBlock (b2, m2);
            busyPeak = juce::jmax (busyPeak, b1.getMagnitude (0, 128));
            quietPeak = juce::jmax (quietPeak, b2.getMagnitude (0, 128));
        }
        check (busyPeak > 0.05f && quietPeak < 1e-4f, "no crosstalk between two instances");
    }

    std::printf ("second output bus\n");
    {
        DrumSynthProcessor p;
        auto layout = p.getBusesLayout();
        layout.outputBuses.getReference (1) = juce::AudioChannelSet::stereo();
        check (p.setBusesLayout (layout), "enable Out 2");
        p.setRateAndBufferSizeDetails (48000.0, 256);
        p.prepareToPlay (48000.0, 256);
        setParam (p, "p_audio_out1", 1.f / 6.f);   // Drum 1 -> "Out 2"
        juce::AudioBuffer<float> buf (4, 256);
        float mainPk = 0.f, out2Pk = 0.f;
        for (int i = 0; i < 100; ++i)
        {
            juce::MidiBuffer m;
            if (i == 0) m.addEvent (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 110), 0);
            buf.clear();
            p.processBlock (buf, m);
            mainPk = juce::jmax (mainPk, buf.getMagnitude (0, 0, 256), buf.getMagnitude (1, 0, 256));
            out2Pk = juce::jmax (out2Pk, buf.getMagnitude (2, 0, 256), buf.getMagnitude (3, 0, 256));
        }
        std::printf ("   main %.4f out2 %.4f\n", mainPk, out2Pk);
        check (out2Pk > 0.05f && mainPk < out2Pk * 0.05f, "kick routed to Out 2 only");
    }

    std::printf ("multichannel out\n");
    {
        DrumSynthProcessor p;
        auto layout = p.getBusesLayout();
        for (int b = 2; b < layout.outputBuses.size(); ++b)
            layout.outputBuses.getReference (b) = juce::AudioChannelSet::stereo();
        check (layout.outputBuses.size() == 8 && p.setBusesLayout (layout), "enable 6 voice outputs");
        p.setRateAndBufferSizeDetails (48000.0, 256);
        p.prepareToPlay (48000.0, 256);
        setParam (p, "note_map", 1.f);
        const int chans = p.getTotalNumOutputChannels();
        // trigger snare (voice 3 -> bus 5) and check it lands only there
        juce::AudioBuffer<float> buf (chans, 256);
        std::vector<float> peak ((size_t) chans, 0.f);
        for (int i = 0; i < 100; ++i)
        {
            juce::MidiBuffer m;
            if (i == 0) m.addEvent (juce::MidiMessage::noteOn (1, 39, (juce::uint8) 110), 0);
            buf.clear();
            p.processBlock (buf, m);
            for (int c = 0; c < chans; ++c) peak[(size_t) c] = juce::jmax (peak[(size_t) c], buf.getMagnitude (c, 0, 256));
        }
        // bus 5 = "Snare" (bus 0 main, 1 out 2, 2-7 voices)
        const int snareFirst = p.getChannelIndexInProcessBlockBuffer (false, 5, 0);
        float others = 0.f;
        for (int c = 0; c < chans; ++c)
            if (c != snareFirst && c != snareFirst + 1) others = juce::jmax (others, peak[(size_t) c]);
        std::printf ("   snare bus %.4f / %.4f, everything else %.5f\n", peak[(size_t) snareFirst], peak[(size_t) snareFirst + 1], others);
        check (chans == 14 && peak[(size_t) snareFirst] > 0.05f && peak[(size_t) snareFirst + 1] > 0.05f && others < 1e-4f,
               "snare plays on its own output only");
    }

    std::printf (failures == 0 ? "ALL TESTS PASSED\n" : "%d TEST(S) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
