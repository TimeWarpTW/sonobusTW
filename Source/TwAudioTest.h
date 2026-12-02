// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Sound comparison test (test copies only - nothing happens without these options):
//   sender:   --test-at-send <wav> [--test-at-qual <format index>]   plays the file to everyone (mic muted)
//   receiver: --test-at-record <folder> [--test-at-seconds N]       records what it hears from others, then quits
// Both use BlackHole 2ch, don't hear or send themselves (no feedback), and set everyone's level to 0 dB.
// The same file is used in the original SonoBus 1.7.2 and in SonobusTW, so both are tested the same way.

#pragma once

#include <JuceHeader.h>
#include "SonobusPluginProcessor.h"

inline void twAudioTestStart (SonobusAudioProcessor * proc, AudioDeviceManager * dm)
{
    const StringArray args = JUCEApplicationBase::getCommandLineParameterArray();
    auto val = [&args] (const String & key) -> String {
        const int i = args.indexOf(key);
        return (i >= 0 && i + 1 < args.size()) ? args[i + 1].unquoted() : String();
    };
    const String sendWav = val("--test-at-send"), recDir = val("--test-at-record");
    if (proc == nullptr || (sendWav.isEmpty() && recDir.isEmpty())) return;

    if (dm != nullptr) {
        auto setup = dm->getAudioDeviceSetup();
        setup.inputDeviceName = setup.outputDeviceName = "BlackHole 2ch";
        setup.sampleRate = 48000.0;
        setup.bufferSize = 256;
        const String err = dm->setAudioDeviceSetup(setup, true);
        std::cout << "AT device: " << (dm->getCurrentAudioDevice() ? dm->getCurrentAudioDevice()->getName() : String("none")) << " " << err << std::endl;
    }
    auto setP = [proc] (const String & id, float v) {
        if (auto * p = proc->getValueTreeState().getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(v));
    };
    setP(SonobusAudioProcessor::paramDry, 0.0f);            // don't hear yourself
    // don't send your input (BlackHole would loop it around): the receiver mutes sending; the
    // sender turns its input down to nothing instead (muting would mute the test file too)
    if (sendWav.isEmpty()) { setP(SonobusAudioProcessor::paramMainSendMute, 1.0f); setP(SonobusAudioProcessor::paramWet, 1.0f); }   // receiver: Out Level 0 dB
    else { setP(SonobusAudioProcessor::paramMainSendMute, 0.0f); setP(SonobusAudioProcessor::paramInGain, 0.0f); }

    if (sendWav.isNotEmpty()) {
        const int qual = val("--test-at-qual").isNotEmpty() ? val("--test-at-qual").getIntValue() : 8;
        setP(SonobusAudioProcessor::paramDefaultSendQual, (float) qual);
        proc->loadURLIntoTransport(URL(File(sendWav)));
        setP(SonobusAudioProcessor::paramSendFileAudio, 1.0f);
        // keep everyone on the chosen send quality and the file playing
        struct Keeper : public Timer {
            SonobusAudioProcessor * p; int q;
            void timerCallback() override {
                for (int i = 0; i < p->getNumberRemotePeers(); ++i)
                    if (p->getRemotePeerAudioCodecFormat(i) != q) p->setRemotePeerAudioCodecFormat(i, q);
                if (!p->getTransportSource().isPlaying()) { p->getTransportSource().setPosition(0.0); p->getTransportSource().start(); }
                if (++ticks % 10 == 0)
                    std::cout << "AT sender: file " << (p->getTransportSource().isPlaying() ? "playing" : "stopped") << " at "
                              << String(p->getTransportSource().getCurrentPosition(), 1) << " of " << String(p->getTransportSource().getLengthInSeconds(), 1)
                              << " s, file level " << String(Decibels::gainToDecibels(p->getFilePlaybackMeterSource().getRMSLevel(0)), 1)
                              << " dB, send level " << String(Decibels::gainToDecibels(p->getSendMeterSource().getRMSLevel(0)), 1)
                              << " dB, peers " << p->getNumberRemotePeers() << std::endl;
                if (ticks % 10 == 0)
                    for (int i = 0; i < p->getNumberRemotePeers(); ++i)
                        std::cout << "AT sender -> " << p->getRemotePeerUserName(i) << ": sendActive " << (int) p->getRemotePeerSendActive(i)
                                  << " sendAllow " << (int) p->getRemotePeerSendAllow(i) << " recvActive " << (int) p->getRemotePeerRecvActive(i)
                                  << " connected " << (int) p->getRemotePeerConnected(i) << std::endl;
            }
            int ticks = 0;
        };
        auto * k = new Keeper(); k->p = proc; k->q = qual; k->startTimer(300);   // lives until the app quits
        std::cout << "AT sending " << sendWav << " at format " << qual << " (" << proc->getAudioCodeFormatName(qual) << ")" << std::endl;
    }

    if (recDir.isNotEmpty()) {
        struct RecvLog : public Timer {
            SonobusAudioProcessor * p; int n = 0;
            void timerCallback() override {
                for (int i = 0; i < p->getNumberRemotePeers(); ++i) {
                    auto * m = p->getRemotePeerRecvMeterSource(i);
                    std::cout << "AT receiver: " << p->getRemotePeerUserName(i) << " connected " << (int) p->getRemotePeerConnected(i)
                              << " recvActive " << (int) p->getRemotePeerRecvActive(i) << " recvAllow " << (int) p->getRemotePeerRecvAllow(i)
                              << " sendActive " << (int) p->getRemotePeerSendActive(i) << " packets " << (long long) p->getRemotePeerPacketsReceived(i)
                              << " level " << String(m ? Decibels::gainToDecibels(m->getRMSLevel(0)) : -999.0f, 1) << " dB" << std::endl;
                }
                if (++n > 20) stopTimer();
            }
        };
        auto * rl = new RecvLog(); rl->p = proc; rl->startTimer(2000);
        const int secs = val("--test-at-seconds").isNotEmpty() ? val("--test-at-seconds").getIntValue() : 20;
        Timer::callAfterDelay(10000, [proc, recDir] {
            for (int i = 0; i < proc->getNumberRemotePeers(); ++i) {
                proc->setRemotePeerLevelGain(i, 1.0f);   // everyone at 0 dB, so only the sound itself is compared
                SonobusAudioProcessor::AudioCodecFormatInfo info;
                if (proc->getRemotePeerReceiveAudioCodecFormat(i, info))
                    std::cout << "AT receiving from " << proc->getRemotePeerUserName(i) << ": " << info.name << std::endl;
            }
            File(recDir).createDirectory();
            URL ret;
            const bool ok = proc->startRecordingToFile(URL(File(recDir)), "received", ret, SonobusAudioProcessor::RecordMixMinusSelf, SonobusAudioProcessor::FileFormatWAV);
            std::cout << "AT recording " << (ok ? "started: " + ret.getLocalFile().getFullPathName() : String("FAILED")) << std::endl;
        });
        Timer::callAfterDelay(10000 + secs * 1000, [proc] {
            proc->stopRecordingToFile();
            std::cout << "AT recording stopped" << std::endl;
            Timer::callAfterDelay(1500, [] { JUCEApplication::quit(); });
        });
    }
}
