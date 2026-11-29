// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: links to lead sheets on realbook.site ("Jazz (Real Book)" on the song card).
//
// Each song has a page named after its title, with versions for each instrument key:
//   https://realbook.site/scores/blue-bossa/       C (piano, guitar, voice)
//   https://realbook.site/scores/blue-bossa/bb/    Bb (trumpet, tenor sax, clarinet)
//   https://realbook.site/scores/blue-bossa/eb/    Eb (alto / baritone sax)
//   https://realbook.site/scores/blue-bossa/bass/  bass clef (trombone, bass, cello)
// The page name is worked out from the title (not checked - the site turns away automated
// requests).

#pragma once

#include <JuceHeader.h>

namespace RealBook
{
    inline String keyLabel (int key)
    {
        switch (key) {
            case 1: return String(CharPointer_UTF8("B\xe2\x99\xad"));
            case 2: return String(CharPointer_UTF8("E\xe2\x99\xad"));
            case 3: return String(CharPointer_UTF8("\xf0\x9d\x84\xa2 Bass"));
            default: return "C";
        }
    }

    inline String keyHint (int key)
    {
        switch (key) {
            case 1: return TRANS("trumpet, tenor sax, clarinet");
            case 2: return TRANS("alto sax, baritone sax");
            case 3: return TRANS("trombone, bass, cello");
            default: return TRANS("piano, guitar, voice");
        }
    }

    // "Água de Beber" -> "agua-de-beber", "Ain't Misbehavin'" -> "aint-misbehavin"
    inline String slugFor (const String & title)
    {
        static const char * from[] = { "\xc3\xa0\xc3\xa1\xc3\xa2\xc3\xa3\xc3\xa4\xc3\xa5", "\xc3\xa8\xc3\xa9\xc3\xaa\xc3\xab",
                                       "\xc3\xac\xc3\xad\xc3\xae\xc3\xaf", "\xc3\xb2\xc3\xb3\xc3\xb4\xc3\xb5\xc3\xb6",
                                       "\xc3\xb9\xc3\xba\xc3\xbb\xc3\xbc", "\xc3\xb1", "\xc3\xa7" };
        static const char to[] = { 'a', 'e', 'i', 'o', 'u', 'n', 'c' };
        String s = title.trim().toLowerCase();
        for (int i = 0; i < 7; ++i) {
            const String chars { CharPointer_UTF8(from[i]) };
            for (auto c : chars) s = s.replaceCharacter(c, (juce_wchar) to[i]);
        }
        s = s.removeCharacters(String(CharPointer_UTF8("'\xe2\x80\x99`")));
        String out;
        bool dash = false;
        for (auto c : s) {
            if (CharacterFunctions::isLetterOrDigit(c) && c < 128) { out << String::charToString(c); dash = false; }
            else if (!dash && out.isNotEmpty()) { out << "-"; dash = true; }
        }
        while (out.endsWith("-")) out = out.dropLastCharacters(1);
        return out;
    }

    inline String pageFor (const String & slug, int key)
    {
        static const char * suffix[] = { "", "bb/", "eb/", "bass/" };
        return "https://realbook.site/scores/" + slug + "/" + suffix[jlimit(0, 3, key)];
    }

    // the site's list of every song, at the title's letter
    inline String indexFor (const String & slug)
    {
        const juce_wchar c = slug.isNotEmpty() ? slug[0] : 0;
        if (c >= 'a' && c <= 'z') return "https://realbook.site/index/#alphalisting-letter-" + String::charToString(c).toUpperCase() + "-1";
        return "https://realbook.site/index/";
    }

    // The link for a title in a key (calls done right away). realbook.site turns away automated
    // requests, so the page isn't checked first: a title spelled differently from the site's
    // shows its "not found" page - the song list (indexFor) is one click from there.
    inline void resolve (const String & title, int key, std::function<void(const String &)> done)
    {
        const String slug = slugFor(title);
        done(slug.isEmpty() ? String("https://realbook.site/index/") : pageFor(slug, key));
    }
}
