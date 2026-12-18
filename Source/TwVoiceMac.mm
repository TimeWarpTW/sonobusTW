// SonobusTW (TW304): say a song's name - Apple's speech recognition from the Mac's default microphone.
// (This file is built without automatic memory management: every alloc has its release in finish().)

#import <Speech/Speech.h>
#import <AVFoundation/AVFoundation.h>
#include "TwVoice.h"

namespace TwVoice
{
    static SFSpeechRecognizer * recognizer = nil;
    static AVAudioEngine * engine = nil;
    static SFSpeechAudioBufferRecognitionRequest * request = nil;
    static SFSpeechRecognitionTask * task = nil;
    static SFSpeechURLRecognitionRequest * fileRequest = nil;   // (test copies)
    static int session = 0;          // each start() is a new session; late answers from an old one are ignored
    static bool active = false;
    static juce::String lastText;
    static juce::StringArray lastHints;
    static bool online = false;   // on-Mac recognition was refused (Dictation off): Apple's online recognition
    // TW318: the language listened for ("" / "en" = English)
    static juce::String lang;
    static SFSpeechRecognizer * newRecognizer()
    {
        const juce::String id = lang == "es" ? "es-ES" : lang == "it" ? "it-IT" : lang == "de" ? "de-DE" : lang == "fr" ? "fr-FR" : lang == "nl" ? "nl-NL" : "en-US";
        return [[SFSpeechRecognizer alloc] initWithLocale: [NSLocale localeWithLocaleIdentifier: [NSString stringWithUTF8String: id.toRawUTF8()]]];
    }
    // Dutch: Macs say they can do it offline but hear nothing without the Dutch Siri files - Apple's online recognition
    static bool onlineOnly() { return lang == "nl"; }
    static juce::String u8 (const char * t) { return juce::String (juce::CharPointer_UTF8 (t)); }
    // TW318: the command words: English always, plus the chosen language's (e.g. German "such" would clash with English)
    static int langIndex() { const juce::StringArray c { "en", "es", "it", "de", "fr", "nl" }; return juce::jmax (0, c.indexOf (lang)); }
    static juce::StringArray enPlus (const juce::StringArray (& t)[6]) { juce::StringArray w (t[0]); if (langIndex() > 0) w.addArray (t[langIndex()]); return w; }
    static juce::StringArray findWords()
    {
        static const juce::StringArray t[6] = { { "find" }, { "busca", "buscar", "busque" }, { "cerca", "trova" }, { "such", "suche", "finde" }, { "cherche", "trouve" }, { "zoek", "vind" } };
        return enPlus (t);
    }
    static juce::StringArray viewWords()
    {
        static const juce::StringArray t[6] = { { "view" }, { "ver", "mira" }, { "vedi", "mostra" }, { "zeig", "zeige" }, { "voir", "montre" }, { "toon", "bekijk" } };
        return enPlus (t);
    }
    static juce::StringArray closeWords()
    {
        static const juce::StringArray t[6] = { { "close" }, { "cierra", "cerrar" }, { "chiudi" }, { u8 ("schlie\xc3\x9f"), u8 ("schlie\xc3\x9f" "e"), "schliess", "schliesse" }, { "ferme", "fermer" }, { "sluit" } };
        return enPlus (t);
    }
    static juce::StringArray chartWords()
    {
        static const juce::StringArray t[6] = { { "chart", "charts" }, { "partitura" }, { "spartito" }, { "noten" }, { "partition" }, { "akkoorden" } };
        return enPlus (t);
    }
    static const juce::StringArray & articles()   { static juce::StringArray w { "the", "la", "el", "lo", "il", "die", "den", "das", "le", "de", "het" }; return w; }
    // a whole word of these, the last one in what was heard: where it starts, and its length (-1 = none)
    static int lastWordOf (const juce::String & low, const juce::StringArray & words, int & len)
    {
        int at = -1; len = 0;
        for (auto & w : words)
            for (int i = low.indexOf (w); i >= 0; i = low.indexOf (i + 1, w)) {
                const int e = i + w.length();
                const bool startOk = i == 0 || ! juce::CharacterFunctions::isLetterOrDigit (low[i - 1]);
                const bool endOk = e >= low.length() || ! juce::CharacterFunctions::isLetterOrDigit (low[e]);
                if (startOk && endOk && i > at) { at = i; len = w.length(); }
            }
        return at;
    }
    static std::function<void (const juce::String &, bool)> textCb;
    static std::function<void (const juce::String &)> endCb;

    // TW304 "find" listening (below): paused while the microphone button is in use
    static bool findWanted = false;
    static juce::uint32 viewUntil = 0;   // TW305: listening for "view" until then (0 = not)
    static bool viewOpen() { return viewUntil != 0 && (juce::int32) (viewUntil - juce::Time::getMillisecondCounter()) > 0; }
    static juce::uint32 choiceUntil = 0;   // TW311: listening for "third choice" ... until then (0 = not)
    static int choiceCount = 0;            // (how many songs the list offers)
    static bool choiceOpen() { return choiceUntil != 0 && (juce::int32) (choiceUntil - juce::Time::getMillisecondCounter()) > 0; }
    static bool wanted() { return findWanted || viewOpen() || choiceOpen(); }   // (the always-on listening is needed)
    static void findLetGo();
    static void findRestartSoon (int ms);

    bool available() { if (@available (macOS 10.15, *)) return true; return false; }   // (older Macs: no button)
    bool listening() { return active; }
    bool hearing() { return active && task != nil; }

    static void stopAudio()
    {
        if (engine != nil) {
            [engine stop];
            [[engine inputNode] removeTapOnBus: 0];
        }
        if (request != nil) [request endAudio];
    }

    static void letGo()
    {
        stopAudio();
        if (task != nil) { [task cancel]; [task release]; task = nil; }
        if (request != nil) { [request release]; request = nil; }
        if (fileRequest != nil) { [fileRequest release]; fileRequest = nil; }
        if (engine != nil) { [engine release]; engine = nil; }
        if (recognizer != nil) { [recognizer release]; recognizer = nil; }
    }

    // all done (or failed): everything let go, then onEnd
    static void finish (const juce::String & error)
    {
        if (! active) return;
        active = false;
        ++session;
        letGo();
        auto cb = endCb;
        textCb = nullptr; endCb = nullptr;
        std::cout << "VOICE " << (error.isEmpty() ? juce::String("finished: \"") + lastText + "\"" : "couldn't listen: " + error) << std::endl;
        if (cb) cb (error);
        if (wanted()) findRestartSoon (600);
    }

    // TW304: the microphone's sound for the recogniser: inputs 1 and 2 mixed into one channel (it expects one voice;
    // an interface like the MOTU M4 gives 8 - its inputs plus "loopback", the computer's own sound - which it can't use).
    // A private copy: what SonobusTW sends and plays is untouched.
    static void listenTo (AVAudioInputNode * input, AVAudioFormat * format, SFSpeechAudioBufferRecognitionRequest * req)
    {
        const AVAudioChannelCount used = juce::jmin ((AVAudioChannelCount) 2, format.channelCount);
        std::cout << "VOICE microphone: " << (int) format.channelCount << " channel(s) at " << (int) format.sampleRate << " Hz - listening to input"
                  << (used > 1 ? "s 1 and 2 mixed" : " 1") << std::endl;
        AVAudioFormat * mono = [[AVAudioFormat alloc] initStandardFormatWithSampleRate: format.sampleRate channels: 1];
        [input installTapOnBus: 0 bufferSize: 1024 format: format block: ^(AVAudioPCMBuffer * buffer, AVAudioTime *) {
            float * const * in = buffer.floatChannelData;
            const AVAudioFrameCount frames = buffer.frameLength;
            if (in == nullptr || frames == 0 || buffer.format.isInterleaved) { [req appendAudioPCMBuffer: buffer]; return; }
            AVAudioPCMBuffer * one = [[AVAudioPCMBuffer alloc] initWithPCMFormat: mono frameCapacity: frames];
            one.frameLength = frames;
            float * out = one.floatChannelData[0];
            const AVAudioChannelCount n = juce::jmin (used, buffer.format.channelCount);
            for (AVAudioFrameCount i = 0; i < frames; ++i) {
                float v = 0.0f;
                for (AVAudioChannelCount c = 0; c < n; ++c) v += in[c][i];
                out[i] = v;   // (summed, not averaged: a mic panned to one side keeps its full level)
            }
            [req appendAudioPCMBuffer: one];
            [one release];
        }];
        [mono release];   // (the block keeps it)
    }

    static void begin (const juce::StringArray & hints)
    {
        lastHints = hints;
        const int mine = session;
        recognizer = newRecognizer();   // (TW318: the chosen language)
        if (recognizer == nil || ! [recognizer isAvailable]) { finish ("Speech recognition isn't available right now on this Mac."); return; }

        // test copies: a recording instead of the microphone (TW_VOICE_TEST_FILE, set by --test-voice)
        const juce::String testFile = juce::SystemStats::getEnvironmentVariable ("TW_VOICE_TEST_FILE", {});
        SFSpeechRecognitionRequest * any = nil;
        if (testFile.isNotEmpty()) {
            fileRequest = [[SFSpeechURLRecognitionRequest alloc] initWithURL: [NSURL fileURLWithPath: [NSString stringWithUTF8String: testFile.toRawUTF8()]]];
            any = fileRequest;
        }
        else {
            request = [[SFSpeechAudioBufferRecognitionRequest alloc] init];
            any = request;
        }
        any.shouldReportPartialResults = YES;
        if (@available (macOS 10.15, *))
            if (recognizer.supportsOnDeviceRecognition && ! online && ! onlineOnly()) any.requiresOnDeviceRecognition = YES;   // (stays on this Mac)
        if (hints.size() > 0) {
            NSMutableArray * words = [NSMutableArray array];
            for (int i = 0; i < juce::jmin (100, hints.size()); ++i)
                [words addObject: [NSString stringWithUTF8String: hints[i].toRawUTF8()]];
            any.contextualStrings = words;
        }

        if (request != nil) {
            engine = [[AVAudioEngine alloc] init];
            AVAudioInputNode * input = [engine inputNode];
            AVAudioFormat * format = [input outputFormatForBus: 0];
            if (format == nil || format.sampleRate <= 0 || format.channelCount == 0) { finish ("No microphone found (the Mac's sound input)."); return; }
            listenTo (input, format, request);
            [engine prepare];
            NSError * err = nil;
            if (! [engine startAndReturnError: &err]) {
                finish ("The microphone couldn't start" + (err != nil ? juce::String (": ") + [[err localizedDescription] UTF8String] : juce::String()) + ".");
                return;
            }
        }

        task = [[recognizer recognitionTaskWithRequest: any resultHandler: ^(SFSpeechRecognitionResult * result, NSError * error) {
            juce::String text;
            const bool last = (result != nil && result.isFinal) || error != nil;
            if (result != nil) text = juce::String (juce::CharPointer_UTF8 ([[[result bestTranscription] formattedString] UTF8String]));   // (TW318: accents kept - "Bésame")
            juce::String problem;
            const bool dictationOff = error != nil && [[error domain] isEqualToString: @"kLSRErrorDomain"] && [error code] == 201 && text.isEmpty();
            if (error != nil) std::cout << "VOICE recognizer said: " << [[error domain] UTF8String] << " " << (int) [error code] << ": " << [[error localizedDescription] UTF8String] << std::endl;
            if (error != nil && text.isEmpty() && lastText.isEmpty())
                problem = "Nothing was heard - try again a little closer to the microphone. (Apple: " + juce::String ([[error localizedDescription] UTF8String]) + ")";
            if (dictationOff) problem = "Saying a song needs Dictation: turn it on in System Settings > Keyboard > Dictation.";
            juce::MessageManager::callAsync ([mine, text, last, problem, dictationOff] {
                if (mine != session || ! active) return;
                if (dictationOff && ! online) {   // on this Mac refused (Dictation off): once more with Apple's online recognition
                    std::cout << "VOICE on-Mac recognition needs Dictation on - trying Apple's online recognition" << std::endl;
                    online = true;
                    ++session;   // (the old attempt's last answers are ignored)
                    letGo();
                    begin (lastHints);
                    return;
                }
                if (text.isNotEmpty()) {
                    lastText = text;
                    if (textCb) textCb (text, last);
                }
                if (last) finish (problem);
            });
        }] retain];
        std::cout << "VOICE listening" << (any.requiresOnDeviceRecognition ? " (on this Mac)" : "") << (testFile.isNotEmpty() ? " to the test recording " + testFile : juce::String()) << std::endl;
    }

    void start (const juce::StringArray & hints,
                std::function<void (const juce::String &, bool)> onText,
                std::function<void (const juce::String &)> onEnd)
    {
        if (active) finish ({});
        if (wanted()) findLetGo();
        ++session;
        active = true;
        lastText.clear();
        textCb = std::move (onText);
        endCb = std::move (onEnd);
        const int mine = session;
        const juce::StringArray h (hints);
        [SFSpeechRecognizer requestAuthorization: ^(SFSpeechRecognizerAuthorizationStatus status) {
            juce::MessageManager::callAsync ([mine, status, h] {
                if (mine != session || ! active) return;
                if (status != SFSpeechRecognizerAuthorizationStatusAuthorized)
                    finish ("SonobusTW isn't allowed to use Speech Recognition. Turn it on in System Settings > Privacy & Security > Speech Recognition.");
                else begin (h);
            });
        }];
    }

    void stop()
    {
        if (! active) return;
        if (task == nil) { finish ("Speech Recognition has not been allowed yet - answer the macOS question, or turn it on in System Settings > Privacy & Security > Speech Recognition."); return; }   // (still asking for permission)
        stopAudio();   // the last words arrive as a final result, then finish()
        const int mine = session;
        juce::Timer::callAfterDelay (3000, [mine] { if (mine == session && active) finish ({}); });   // (in case no final result comes)
    }

    // ---- TW304: always listening for "find" + a song's name ----
    static int findGen = 0;
    static SFSpeechRecognizer * fRecognizer = nil;
    static AVAudioEngine * fEngine = nil;
    static SFSpeechAudioBufferRecognitionRequest * fRequest = nil;
    static SFSpeechURLRecognitionRequest * fFileRequest = nil;   // (test copies)
    static SFSpeechRecognitionTask * fTask = nil;
    static juce::String fStatus, fPending;
    static juce::uint32 fPendingMs = 0, fStartedMs = 0;
    static int fTestPlayed = 0;   // (test copies: how many recordings played)

    std::function<void (const juce::String &)> & onFind() { static std::function<void (const juce::String &)> f; return f; }
    std::function<juce::StringArray()> & findHints() { static std::function<juce::StringArray()> f; return f; }
    bool findListening() { return findWanted; }
    juce::String findStatus() { return fStatus; }

    static void findLetGo()
    {
        ++findGen;
        if (fEngine != nil) { [fEngine stop]; [[fEngine inputNode] removeTapOnBus: 0]; [fEngine release]; fEngine = nil; }
        if (fRequest != nil) { [fRequest endAudio]; [fRequest release]; fRequest = nil; }
        if (fFileRequest != nil) { [fFileRequest release]; fFileRequest = nil; }
        if (fTask != nil) { [fTask cancel]; [fTask release]; fTask = nil; }
        if (fRecognizer != nil) { [fRecognizer release]; fRecognizer = nil; }
        fPending.clear();
    }

    static void findBegin();

    static void findRestartSoon (int ms)
    {
        findLetGo();
        const int g = findGen;
        juce::Timer::callAfterDelay (ms, [g] { if (g == findGen && wanted() && ! active) findBegin(); });
    }

    // the song after the last "find" heard ("" = none yet)
    static juce::String songAfterFind (const juce::String & heard)
    {
        int len = 0;
        const int at = lastWordOf (heard.toLowerCase(), findWords(), len);   // TW318: "find", "busca", "cerca", "such", "cherche", "zoek" ...
        if (at < 0) return {};
        return heard.substring (at + len).trimCharactersAtStart (" ,.:;!?-").trimCharactersAtEnd (" .,!?").trim();
    }

    // TW305: "view" said on its own (a word: not "review", "interview")
    static bool saidView (const juce::String & heard)
    {
        int len = 0;
        return lastWordOf (heard.toLowerCase(), viewWords(), len) >= 0;   // TW318: "view", "ver", "vedi", "zeig", "voir", "toon"
    }

    // TW311: a choice said ("third choice", "number 3", "option three", "the third one", "3rd") -> 3; 0 = none.
    // Ordinals count on their own; plain numbers only after "number", "choice", "option" or "pick" (or said alone).
    static int saidChoice (const juce::String & heard)
    {
        // TW318: ordinals and numbers 1-10 - English, plus the chosen language
        static const juce::StringArray ordT[6][10] = {
            { { "first", "1st" }, { "second", "2nd" }, { "third", "3rd" }, { "fourth", "4th" }, { "fifth", "5th" }, { "sixth", "6th" }, { "seventh", "7th" }, { "eighth", "8th" }, { "ninth", "9th" }, { "tenth", "10th" } },
            { { "primero", "primera", "primer" }, { "segundo", "segunda" }, { "tercero", "tercera", "tercer" }, { "cuarto", "cuarta" }, { "quinto", "quinta" }, { "sexto", "sexta" },
              { u8 ("s\xc3\xa9ptimo"), u8 ("s\xc3\xa9ptima"), "septimo", "septima" }, { "octavo", "octava" }, { "noveno", "novena" }, { u8 ("d\xc3\xa9" "cimo"), u8 ("d\xc3\xa9" "cima"), "decimo", "decima" } },
            { { "primo", "prima" }, { "secondo", "seconda" }, { "terzo", "terza" }, { "quarto", "quarta" }, { "quinto", "quinta" }, { "sesto", "sesta" }, { "settimo", "settima" }, { "ottavo", "ottava" }, { "nono", "nona" }, { "decimo", "decima" } },
            { { "erste", "erster", "ersten", "erstes" }, { "zweite", "zweiter", "zweiten", "zweites" }, { "dritte", "dritter", "dritten", "drittes" }, { "vierte", "vierter", "vierten", "viertes" },
              { u8 ("f\xc3\xbcnfte"), u8 ("f\xc3\xbcnfter"), u8 ("f\xc3\xbcnften"), "fuenfte" }, { "sechste", "sechster", "sechsten" }, { "siebte", "siebter", "siebten" }, { "achte", "achter", "achten" }, { "neunte", "neunter", "neunten" }, { "zehnte", "zehnter", "zehnten" } },
            { { "premier", u8 ("premi\xc3\xa8re") }, { u8 ("deuxi\xc3\xa8me"), "second", "seconde" }, { u8 ("troisi\xc3\xa8me") }, { u8 ("quatri\xc3\xa8me") }, { u8 ("cinqui\xc3\xa8me") }, { u8 ("sixi\xc3\xa8me") },
              { u8 ("septi\xc3\xa8me") }, { u8 ("huiti\xc3\xa8me") }, { u8 ("neuvi\xc3\xa8me") }, { u8 ("dixi\xc3\xa8me") } },
            { { "eerste" }, { "tweede" }, { "derde" }, { "vierde" }, { "vijfde" }, { "zesde" }, { "zevende" }, { "achtste" }, { "negende" }, { "tiende" } } };
        static const juce::StringArray numT[6][10] = {
            { { "one" }, { "two" }, { "three" }, { "four" }, { "five" }, { "six" }, { "seven" }, { "eight" }, { "nine" }, { "ten" } },
            { { "uno", "una" }, { "dos" }, { "tres" }, { "cuatro" }, { "cinco" }, { "seis" }, { "siete" }, { "ocho" }, { "nueve" }, { "diez" } },
            { { "uno", "una" }, { "due" }, { "tre" }, { "quattro" }, { "cinque" }, { "sei" }, { "sette" }, { "otto" }, { "nove" }, { "dieci" } },
            { { "eins" }, { "zwei" }, { "drei" }, { "vier" }, { u8 ("f\xc3\xbcnf") }, { "sechs" }, { "sieben" }, { "acht" }, { "neun" }, { "zehn" } },
            { { "un", "une" }, { "deux" }, { "trois" }, { "quatre" }, { "cinq" }, { "six" }, { "sept" }, { "huit" }, { "neuf" }, { "dix" } },
            { { "een" }, { "twee" }, { "drie" }, { "vier" }, { "vijf" }, { "zes" }, { "zeven" }, { "acht" }, { "negen" }, { "tien" } } };
        static const juce::StringArray nwT[6] = { { "number", "choice", "option", "pick", "#" }, { u8 ("n\xc3\xbamero"), "numero", u8 ("opci\xc3\xb3n"), "opcion" }, { "numero", "opzione", "scelta" },
                                                  { "nummer", "wahl", "option" }, { u8 ("num\xc3\xa9ro"), "numero", "choix", "option" }, { "nummer", "keuze", "optie" } };
        const int L = langIndex();
        juce::StringArray ordinals[10], numbers[10];
        for (int i = 0; i < 10; ++i) {
            ordinals[i] = ordT[0][i]; numbers[i] = numT[0][i];
            if (L > 0) { ordinals[i].addArray (ordT[L][i]); numbers[i].addArray (numT[L][i]); }
        }
        const juce::StringArray numberWords = enPlus (nwT);
        juce::StringArray w = juce::StringArray::fromTokens (heard.toLowerCase().replaceCharacters (".,!?:;-", "       "), " ", "");
        w.removeEmptyStrings();
        auto numberOf = [&] (const juce::String & t) -> int {
            for (int i = 0; i < 10; ++i) if (numbers[i].contains (t) || t == juce::String (i + 1)) return i + 1;
            return 0;   // ("won", "to", "too": too easily misheard - not numbers)
        };
        auto ordinalOf = [&] (juce::String t) -> int {
            for (int i = 0; i < 10; ++i) if (ordinals[i].contains (t)) return i + 1;
            // written short: "3º", "3ª", "3e", "3ème", "3de", "3ste", "3o", "3a" (Spanish, Italian, French, Dutch)
            const int n = t.initialSectionContainingOnly ("0123456789").getIntValue();
            const juce::String rest = t.fromFirstOccurrenceOf (juce::String (n), false, false);
            if (n >= 1 && n <= 10 && rest.isNotEmpty() && juce::StringArray { u8 ("\xc2\xba"), u8 ("\xc2\xaa"), "e", u8 ("\xc3\xa8me"), "eme", "de", "ste", "o", "a" }.contains (rest)) return n;
            return 0;
        };
        int found = 0;   // (the last one said counts)
        for (int k = 0; k < w.size(); ++k) {
            const juce::String t = w[k];
            if (const int o = ordinalOf (t)) found = o;
            if (numberWords.contains (t) && k + 1 < w.size()) if (const int n = numberOf (w[k + 1])) found = n;
            if (w.size() == 1) if (const int n = numberOf (t)) found = n;   // just "three" / "tres" / "drei"
            if (w.size() == 2 && k == 1 && articles().contains (w[0])) if (const int n = numberOf (t)) found = n;   // "die 3", "la 3"
        }
        return found;
    }
    // TW312: "close chart" (or "close the chart", "close charts") said together
    static bool saidCloseChart (const juce::String & heard)
    {
        // TW318: "close (the) chart", "cierra la partitura", "chiudi lo spartito", "schließ die Noten", "ferme la partition", "sluit de akkoorden"
        juce::StringArray w = juce::StringArray::fromTokens (heard.toLowerCase().replaceCharacters (".,!?:;-'", "        "), " ", "");
        w.removeEmptyStrings();
        for (int k = 0; k + 1 < w.size(); ++k) {
            if (! closeWords().contains (w[k])) continue;
            const juce::String next = articles().contains (w[k + 1]) && k + 2 < w.size() ? w[k + 2] : w[k + 1];
            if (chartWords().contains (next)) return true;
        }
        return false;
    }
    static int choicePending = 0;
    static juce::uint32 choicePendingMs = 0;
    static void choiceFire()
    {
        const int n = choicePending;
        choicePending = 0;
        if (n <= 0 || ! choiceOpen()) return;
        if (n > choiceCount) {
            std::cout << "VOICE heard choice " << n << " - the list has only " << choiceCount << ": ignored" << std::endl;
            findRestartSoon (300);   // (fresh: listening for another)
            return;
        }
        choiceUntil = 0;
        std::cout << "VOICE heard choice " << n << " of " << choiceCount << std::endl;
        findRestartSoon (400);
        if (auto & f = onChoice()) f (n);
    }

    static void viewFire()
    {
        viewUntil = 0;
        std::cout << "VOICE heard \"view\"" << std::endl;
        findRestartSoon (400);   // (find listening carries on; with it off, this stops - see FindTimer)
        if (auto & f = onView()) f();
    }

    static void findFire()
    {
        const juce::String song = fPending;
        fPending.clear();
        if (song.isEmpty()) return;
        juce::String title = song;
        bool andView = false;   // TW305: "find Mustang Sally ... view" in one go
        {   // (TW318: or "ver", "vedi", "zeig", "voir", "toon")
            const juce::String lastWord = title.fromLastOccurrenceOf (" ", false, false).toLowerCase();
            if (title.containsChar (' ') && viewWords().contains (lastWord)) { title = title.upToLastOccurrenceOf (" ", false, false).trim(); andView = title.isNotEmpty(); }
        }
        std::cout << "VOICE heard \"find " << title << "\"" << (andView ? " then \"view\"" : "") << std::endl;
        findRestartSoon (400);   // (a fresh start: what was heard so far doesn't count again)
        if (auto & f = onFind()) f (title);
        if (andView) juce::Timer::callAfterDelay (300, [] { viewFire(); });   // (TW318: 0.6 -> 0.3 s)
    }

    // checks now and then: a song after "find" and then a short pause = go; a fresh start before Apple's 1-minute limit
    struct FindTimer : public juce::Timer
    {
        void timerCallback() override
        {
            if (viewUntil != 0 && ! viewOpen()) { viewUntil = 0; std::cout << "VOICE \"view\" not heard in time" << std::endl; if (! findWanted) { findLetGo(); fStatus = "Off"; } }
            if (choiceUntil != 0 && ! choiceOpen()) { choiceUntil = 0; choicePending = 0; std::cout << "VOICE no choice heard in time" << std::endl; if (! wanted()) { findLetGo(); fStatus = findWanted ? fStatus : juce::String ("Off"); } }
            if (! wanted()) { stopTimer(); return; }
            const juce::uint32 t = juce::Time::getMillisecondCounter();
            if (choicePending > 0 && t - choicePendingMs > 600) { choiceFire(); return; }   // TW311 (a short pause: "third" isn't "thirty"; TW318: 0.9 -> 0.6 s)
            if (fPending.isNotEmpty() && t - fPendingMs > 800) { findFire(); return; }   // (TW318: 1.5 -> 0.8 s of quiet after the title)
            if (fTask != nil && fPending.isEmpty() && t - fStartedMs > 50000) findRestartSoon (100);
        }
    };
    static FindTimer & findTimer() { static FindTimer t; return t; }

    static void findBegin()
    {
        if (! wanted() || active) return;
        findLetGo();
        const int g = findGen;
        fStartedMs = juce::Time::getMillisecondCounter();
        fRecognizer = newRecognizer();   // (TW318)
        if (fRecognizer == nil || ! [fRecognizer isAvailable]) {
            fStatus = "Speech recognition isn't available right now - trying again soon.";
            findRestartSoon (10000);
            return;
        }
        const juce::String testFile = juce::SystemStats::getEnvironmentVariable ("TW_VOICE_FIND_FILE", {});
        SFSpeechRecognitionRequest * any = nil;
        if (testFile.isNotEmpty()) {
            const juce::StringArray files = juce::StringArray::fromTokens (testFile, "|", "");   // (one per start)
            if (fTestPlayed >= files.size()) { fStatus = "Test recording heard."; return; }
            const juce::String file = files[fTestPlayed++];
            std::cout << "VOICE test recording: " << file << std::endl;
            fFileRequest = [[SFSpeechURLRecognitionRequest alloc] initWithURL: [NSURL fileURLWithPath: [NSString stringWithUTF8String: file.toRawUTF8()]]];
            any = fFileRequest;
        }
        else {
            fRequest = [[SFSpeechAudioBufferRecognitionRequest alloc] init];
            any = fRequest;
        }
        any.shouldReportPartialResults = YES;
        if (@available (macOS 10.15, *))
            if (fRecognizer.supportsOnDeviceRecognition && ! online && ! onlineOnly()) any.requiresOnDeviceRecognition = YES;
        NSMutableArray * words = [NSMutableArray array];
        for (auto & fw : findWords()) [words addObject: [NSString stringWithUTF8String: fw.toRawUTF8()]];   // (TW318: in every language)
        const juce::StringArray hints = findHints() ? findHints()() : juce::StringArray();
        for (int i = 0; i < juce::jmin (100, hints.size()); ++i)
            [words addObject: [NSString stringWithUTF8String: ("find " + hints[i]).toRawUTF8()]];
        any.contextualStrings = words;

        if (fRequest != nil) {
            fEngine = [[AVAudioEngine alloc] init];
            AVAudioInputNode * input = [fEngine inputNode];
            AVAudioFormat * format = [input outputFormatForBus: 0];
            if (format == nil || format.sampleRate <= 0 || format.channelCount == 0) { fStatus = "No microphone found - trying again soon."; findRestartSoon (10000); return; }
            listenTo (input, format, fRequest);
            [fEngine prepare];
            NSError * err = nil;
            if (! [fEngine startAndReturnError: &err]) { fStatus = "The microphone couldn't start - trying again soon."; findRestartSoon (10000); return; }
        }

        fTask = [[fRecognizer recognitionTaskWithRequest: any resultHandler: ^(SFSpeechRecognitionResult * result, NSError * error) {
            juce::String text;
            if (result != nil) text = juce::String (juce::CharPointer_UTF8 ([[[result bestTranscription] formattedString] UTF8String]));   // (TW318: accents kept - "Bésame")
            const bool last = (result != nil && result.isFinal) || error != nil;
            const bool dictationOff = error != nil && [[error domain] isEqualToString: @"kLSRErrorDomain"] && [error code] == 201;
            if (error != nil) std::cout << "VOICE find recognizer said: " << [[error domain] UTF8String] << " " << (int) [error code] << ": " << [[error localizedDescription] UTF8String] << std::endl;
            juce::MessageManager::callAsync ([g, text, last, dictationOff] {
                if (g != findGen || ! wanted()) return;
                if (findWanted && saidCloseChart (text)) {   // TW312
                    std::cout << "VOICE heard \"close chart\"" << std::endl;
                    findRestartSoon (400);
                    if (auto & f = onCloseChart()) f();
                    return;
                }
                if (viewOpen() && saidView (text)) { viewFire(); return; }   // TW305
                if (choiceOpen()) {   // TW311
                    const int n = saidChoice (text);
                    if (last && text.isNotEmpty()) std::cout << "VOICE heard while the list is up: \"" << text << "\"" << (n > 0 ? " = choice " + juce::String (n) : juce::String (" (not a choice)")) << std::endl;
                    if (n > 0 && n != choicePending) { choicePending = n; choicePendingMs = juce::Time::getMillisecondCounter(); }
                    if (last && choicePending > 0) { choiceFire(); return; }
                }
                const juce::String song = findWanted ? songAfterFind (text) : juce::String();
                if (song.isNotEmpty() && song != fPending) { fPending = song; fPendingMs = juce::Time::getMillisecondCounter(); }
                if (! last) return;
                if (fPending.isNotEmpty()) { findFire(); return; }
                if (dictationOff && ! online) { online = true; fTestPlayed = juce::jmax (0, fTestPlayed - 1); findRestartSoon (100); return; }
                // ended (a pause, or an error): start again - slower if it keeps ending at once
                const bool quick = juce::Time::getMillisecondCounter() - fStartedMs < 3000;
                findRestartSoon (quick ? 5000 : 300);
            });
        }] retain];
        fStatus = juce::String (findWanted ? "Listening for \"find\"" : choiceOpen() ? "Listening for a choice" : "Listening for \"view\"") + (viewOpen() && findWanted ? " and \"view\"" : "") + (choiceOpen() && findWanted ? " and a choice" : "")
                + (online || onlineOnly() ? " (Apple's online recognition)" : " (on this Mac)");
        std::cout << "VOICE " << fStatus << (testFile.isNotEmpty() ? " - test recording " + testFile : juce::String()) << std::endl;
    }

    void setFindListening (bool on)
    {
        if (on == findWanted) return;
        findWanted = on;
        if (! on) { viewUntil = 0; findLetGo(); findTimer().stopTimer(); fStatus = "Off"; std::cout << "VOICE find listening off" << std::endl; return; }
        fStatus = "Starting...";
        findTimer().startTimer (200);
        [SFSpeechRecognizer requestAuthorization: ^(SFSpeechRecognizerAuthorizationStatus status) {
            juce::MessageManager::callAsync ([status] {
                if (! findWanted) return;
                if (status != SFSpeechRecognizerAuthorizationStatusAuthorized) {
                    fStatus = "SonobusTW isn't allowed to use Speech Recognition (System Settings > Privacy & Security > Speech Recognition).";
                    std::cout << "VOICE find: " << fStatus << std::endl;
                    return;
                }
                if (! active) findBegin();
            });
        }];
    }

    std::function<void()> & onView() { static std::function<void()> f; return f; }

    void listenForView (int seconds)
    {
        viewUntil = juce::Time::getMillisecondCounter() + (juce::uint32) juce::jmax (1, seconds) * 1000;
        if (viewUntil == 0) viewUntil = 1;
        std::cout << "VOICE listening for \"view\" for " << seconds << " s" << std::endl;
        findTimer().startTimer (200);
        if (findWanted) return;   // (already listening: "view" is looked for too)
        [SFSpeechRecognizer requestAuthorization: ^(SFSpeechRecognizerAuthorizationStatus status) {
            juce::MessageManager::callAsync ([status] {
                if (status == SFSpeechRecognizerAuthorizationStatusAuthorized && viewOpen() && ! active) findRestartSoon (300);
            });
        }];
    }

    std::function<void (int)> & onChoice() { static std::function<void (int)> f; return f; }

    void listenForChoice (int count, int seconds)
    {
        choiceCount = juce::jlimit (0, 10, count);
        if (choiceCount <= 0) return;
        choicePending = 0;
        choiceUntil = juce::Time::getMillisecondCounter() + (juce::uint32) juce::jmax (1, seconds) * 1000;
        if (choiceUntil == 0) choiceUntil = 1;
        std::cout << "VOICE listening for a choice (1-" << choiceCount << ") for " << seconds << " s" << std::endl;
        findTimer().startTimer (200);
        if (findWanted && ! active) { findRestartSoon (300); return; }   // (fresh: what was said before doesn't count)
        [SFSpeechRecognizer requestAuthorization: ^(SFSpeechRecognizerAuthorizationStatus status) {
            juce::MessageManager::callAsync ([status] {
                if (status == SFSpeechRecognizerAuthorizationStatusAuthorized && choiceOpen() && ! active) findRestartSoon (300);
            });
        }];
    }

    void stopChoice()
    {
        if (choiceUntil == 0) return;
        choiceUntil = 0; choicePending = 0;
        std::cout << "VOICE choice listening ended (the list closed)" << std::endl;
    }

    std::function<void()> & onCloseChart() { static std::function<void()> f; return f; }

    // TW318: the language listened for - a change starts listening afresh in the new language
    void setLanguage (const juce::String & code)
    {
        const juce::String c = languageCodes().contains (code) ? code : juce::String ("en");
        if (c == lang || (lang.isEmpty() && c == "en")) { lang = c; return; }
        lang = c;
        online = false;   // (the new language may work on this Mac)
        std::cout << "VOICE language: " << languageName (lang) << std::endl;
        if (wanted()) findRestartSoon (300);
    }
    juce::String language() { return lang.isEmpty() ? juce::String ("en") : lang; }
    juce::StringArray languageCodes() { return { "en", "es", "it", "de", "fr", "nl" }; }
    juce::String languageName (const juce::String & c)
    {
        return c == "es" ? u8 ("Espa\xc3\xb1ol") : c == "it" ? juce::String ("Italiano") : c == "de" ? juce::String ("Deutsch")
             : c == "fr" ? u8 ("Fran\xc3\xa7" "ais") : c == "nl" ? juce::String ("Nederlands") : juce::String ("English");
    }
}
