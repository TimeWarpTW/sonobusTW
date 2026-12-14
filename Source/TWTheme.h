// SonobusTW themes (Options > Theme), modelled on the themes of the Lounge Songs page.
// "Classic" is the normal SonobusTW look. A theme only changes colours on your own screen.
// The level meters keep green / yellow / red, and warnings keep their colours, in every theme.

#pragma once

#include <JuceHeader.h>

namespace TwTheme
{
    struct Theme
    {
        const char * id;        // saved in the settings
        const char * name;      // shown in Options > Theme
        uint32 bgTop, bgBottom; // window background (top -> bottom gradient)
        uint32 panel;           // tints the panels (player rows, chat, side panels)
        uint32 text;            // general text
        uint32 accent;          // buttons that are on, slider knobs
        uint32 accent2;         // slider tracks, tick boxes, highlights
        uint32 button;          // buttons that are off
        uint32 title;           // the "SonobusTW" title
        bool light = false;     // white backdrop with dark text and icons (TW130)
    };

    // index 0 is Classic: its colours aren't used (the original colours are kept exactly)
    inline const Theme * themes()
    {
        static const Theme list[] = {
            //  id               name              bgTop       bgBottom    panel       text        accent      accent2     button      title       light
            { "classic",      "Classic",       0xff111111, 0xff111111, 0xff1c1c1c, 0xffcccccc, 0xff806699, 0xff1a6699, 0xff262626, 0xff48f773 },
            { "lounge",       "Green",         0xff0b4a3c, 0xff0a3a30, 0xff16614e, 0xfff3efdc, 0xffc9a44c, 0xff3fbe8e, 0xff1d7a62, 0xffe8cd7a },
            { "ocean",        "Ocean",         0xff0a4f80, 0xff07405f, 0xff1a6a95, 0xffe6f7ff, 0xff3ab7d9, 0xff2fd0c0, 0xff1f7aa8, 0xff7fe9ff },
            { "stoner",       "Shamrock",      0xff1f5a28, 0xff123a18, 0xff2f6a35, 0xffeefbdc, 0xff6bdc4a, 0xffc58cff, 0xff3d7f44, 0xffb8f55a },
            { "christmas",    "Christmas Mint", 0xfffff8f0, 0xffeef5ee, 0xffffffff, 0xff1a1a1a, 0xffd6001c, 0xff1f9d4c, 0xffe6eee6, 0xffc8102e, true },
            { "newyear",      "New Year",      0xff1a1d4a, 0xff10123a, 0xff2a2e60, 0xfffdf6e3, 0xffd4a13a, 0xffffd76a, 0xff3a3e70, 0xffffd76a },
            { "canadian",     "Pink Poodle",   0xfffff5f5, 0xfff5e8e8, 0xffffffff, 0xff1a1a1a, 0xffc8102e, 0xff8f0a20, 0xfff0dede, 0xffc8102e, true },
            { "grey",         "Grey",          0xff4c4f55, 0xff383b40, 0xff575a61, 0xfff2f2f2, 0xffc4c8cf, 0xff8fa3b8, 0xff676b73, 0xffe6e6e6 },   // TW153 (Hippie removed)
            { "newyork",      "Evening",       0xff2a3040, 0xff151a28, 0xff323a4e, 0xfff5f7ff, 0xffffcc00, 0xffffd54a, 0xff454d63, 0xffffcc00 },
            { "halloween",    "Autumn",        0xff4a2205, 0xff2a1203, 0xff5a2a08, 0xffffeedd, 0xffff7a00, 0xffffa630, 0xff7a3a0c, 0xffff8a1a },
            { "bassplayer",   "Earth",         0xff4a3422, 0xff2a1d14, 0xff5a4430, 0xfff7ead3, 0xfff2b441, 0xff6fbf4a, 0xff6a4a2a, 0xfff2b441 },
            // TW161 band themes
            { "rush",         "Rush",          0xff050404, 0xff000000, 0xff0e0b0c, 0xff6a84e6, 0xff9e3236, 0xff3550c0, 0xff1e1517, 0xff13b4d4 },   // TW205: the 2112 cover - black, the star's red, its glow; TW239: text the "2112" blue (brighter, to read), the title the "RUSH" turquoise
            { "milesdavis",   "Miles Davis",   0xff221d18, 0xff0d0b09, 0xff1f2a2e, 0xffeeeadf, 0xff6fa0bf, 0xff5f8f98, 0xff35565e, 0xff7fb0cf },   // TW212: Kind of Blue cover - warm dark photo, off-white type, steel-blue title and "on" buttons, blue-grey suit for buttons, panels and sliders
            { "metallica",    "Metallica",     0xff0d0d0d, 0xff050505, 0xff141414, 0xffcfcfcf, 0xff6a6a6a, 0xff545454, 0xff1e1e1e, 0xff9a9a9a },   // TW241: the "Black Album" - black, with dark greys
            { "beatles",      "Beatles",       0xff2b2e28, 0xff1a1c18, 0xff2e302a, 0xfff0eadb, 0xff4f8fa3, 0xff6f8f62, 0xff3a3c34, 0xfff0eadb },   // TW244: Abbey Road - sky blue, tree green, asphalt grey, the crossing's off-white
            { "stevie",       "Stevie Wonder", 0xff3a1f19, 0xff22120e, 0xff35201b, 0xfffbe8d2, 0xffc9694a, 0xffd9a35e, 0xff4a2c24, 0xffeec07a },   // TW243: Songs in the Key of Life - its oranges, corals and golds, softened and darkened
            { "u2",           "U2",            0xff2b2520, 0xff100e0b, 0xff2a1a1e, 0xffeae4d9, 0xff8a1839, 0xffa2804c, 0xff3a2a26, 0xffc29a5c },   // TW240: The Unforgettable Fire cover - raspberry-maroon bands, gold lettering, a sepia photo with cream highlights
            { "ledzeppelin",  "Led Zeppelin",  0xff1f1d1b, 0xff0a0909, 0xff1c1a18, 0xfff0ebe0, 0xffe0662a, 0xffd98a3a, 0xff2e2b28, 0xffe8743a },   // TW256: the first album cover - a black-and-white ink drawing of the airship on fire, the orange "LED ZEPPELIN" lettering
            { "jazzlabel",    "Jazz Notes",    0xff1c1c1c, 0xff0a0a0a, 0xff181818, 0xfff2efe6, 0xff1e6fd9, 0xff5b9be6, 0xff2a2a2a, 0xff8cc4ff },   // TW257: plain black and greys, off-white type, a 1950s jazz-label blue for highlights
        };
        return list;
    }
    inline int count() { return 19; }   // TW287: Jazz Label renamed Jazz Notes (id still "jazzlabel"); TW257: Jazz Label in; TW256: Led Zeppelin in; TW244: Beatles in, AC/DC out;   // TW240: U2 added; TW243: Stevie Wonder in; Spicy, Purple, Springsteen, Spring Green, French, US and GTI out   // TW161: six band themes added; TW152: Neon, Funky, Party out; TW153: Hippie out, Grey in (a removed one opens as Classic)

    inline int & currentIndex() { static int idx = 0; return idx; }
    // TW169: Options > Theme color - turns all of a theme's colours around the colour wheel
    // (0 = the theme's own colours; -0.5..0.5 = a half turn either way). TW238: Classic too (its coloured parts).
    inline float & hueShift() { static float h = 0.0f; return h; }
    inline const Theme & current()
    {
        const Theme & base = themes()[jlimit(0, count() - 1, currentIndex())];
        if (hueShift() == 0.0f) return base;
        static Theme shifted = base;
        static int forIndex = -1;
        static float forShift = 0.0f;
        if (forIndex != currentIndex() || forShift != hueShift()) {
            auto turn = [] (uint32 c) { return Colour(c).withRotatedHue(hueShift()).getARGB(); };
            shifted = base;
            shifted.bgTop = turn(base.bgTop);     shifted.bgBottom = turn(base.bgBottom);
            shifted.panel = turn(base.panel);     shifted.text = turn(base.text);
            shifted.accent = turn(base.accent);   shifted.accent2 = turn(base.accent2);
            shifted.button = turn(base.button);   shifted.title = turn(base.title);
            forIndex = currentIndex();
            forShift = hueShift();
        }
        return shifted;
    }
    inline bool isClassic() { return currentIndex() == 0; }

    inline int indexOf (const String & id)
    {
        for (int i = 0; i < count(); ++i) if (id == themes()[i].id) return i;
        return 0;
    }
    inline void setCurrent (const String & id) { currentIndex() = indexOf(id); }

    // a panel colour in the current theme: Classic keeps it as it is, other themes blend it
    // with the theme's panel colour (keeping its transparency)
    inline bool isLight() { return current().light; }

    inline Colour tint (Colour original)
    {
        if (isClassic()) return hueShift() == 0.0f ? original : original.withRotatedHue(hueShift());   // TW238
        if (isLight()) {
            // white themes: the darker the original panel, the closer to the theme's white;
            // lighter originals (raised panels) become a little greyer, so the layering stays
            return Colour(current().panel).withMultipliedBrightness(1.0f - 0.35f * original.getBrightness()).withAlpha(original.getAlpha());
        }
        return original.interpolatedWith(Colour(current().panel), 0.8f).withAlpha(original.getAlpha());
    }

    // text colour in the current theme: on the white themes, light text becomes dark
    // (keeping its transparency); otherwise unchanged
    inline Colour fixText (Colour c)
    {
        if (!isLight() || c.getPerceivedBrightness() < 0.55f) return c;
        return Colour(0xff161616).withAlpha(jmax(0.6f, c.getFloatAlpha()));
    }

    // text drawn on top of a filled colour: dark on light fills (white themes only), else as it is
    inline Colour textOver (Colour fill, Colour c)
    {
        if (!isLight()) return c;
        const Colour seen = Colours::white.overlaidWith(fill);
        if (seen.getPerceivedBrightness() > 0.6f) return fixText(c);
        // a dark fill (e.g. a green "Who?" button, a black box): keep the text light
        return c.getPerceivedBrightness() < 0.55f ? Colours::white.withAlpha(jmax(0.75f, c.getFloatAlpha())) : c;
    }

    // everything registered below, so a theme change reaches it even while it's out of sight
    // (e.g. on a tab that isn't showing)
    inline Array<Component::SafePointer<Component>> & registered() { static Array<Component::SafePointer<Component>> r; return r; }
    inline void remember (Component & c)
    {
        auto & r = registered();
        r.removeIf([] (const Component::SafePointer<Component> & sp) { return sp == nullptr; });
        r.addIfNotAlreadyThere(Component::SafePointer<Component>(&c));
    }

    // a list with its own fixed background colour: follows the theme now and after changes
    inline void themeListBg (ListBox & lb, Colour original)
    {
        lb.getProperties().set("twListBg", (int64) original.getARGB());
        lb.setColour(ListBox::backgroundColourId, tint(original));
        remember(lb);
    }


    // fixed-colour background shapes (stats boxes, metronome box, ...): registered once when
    // made, then they follow the theme like the panels do
    inline void applyBg (DrawableShape & s)
    {
        auto & p = s.getProperties();
        if (p.contains("twBgFill")) s.setFill(tint(Colour((uint32) (int64) p["twBgFill"])));
    }
    inline void registerBg (DrawableShape & s)
    {
        auto & p = s.getProperties();
        if (!p.contains("twBgFill") && s.getFill().isColour()) p.set("twBgFill", (int64) s.getFill().colour.getARGB());
        applyBg(s);
        remember(s);
    }
    inline void applyBgTree (Component * c)
    {
        if (auto * s = dynamic_cast<DrawableShape*>(c)) applyBg(*s);
        // lists with their own fixed background colour (e.g. Who's here)
        if (auto * lb = dynamic_cast<ListBox*>(c)) {
            if (lb->isColourSpecified(ListBox::backgroundColourId)) {
                auto & p = lb->getProperties();
                if (!p.contains("twListBg")) p.set("twListBg", (int64) lb->findColour(ListBox::backgroundColourId).getARGB());
                lb->setColour(ListBox::backgroundColourId, tint(Colour((uint32) (int64) p["twListBg"])));
            }
        }
        for (auto * ch : c->getChildren()) applyBgTree(ch);
    }

    // TW275: a theme change reaches windows and pop-ups that were closed at the time (Options, a player's
    // options, effects...): each window carries the theme "generation" it was coloured for; one that opens
    // with an older one is recoloured right away. Typed text in one-line boxes takes the theme's text colour
    // (it keeps the colour it was typed in otherwise - e.g. white on a white theme's light box).
    inline int & generation() { static int g = 0; return g; }
    inline void recolourTextTree (Component * c)
    {
        if (auto * te = dynamic_cast<TextEditor*>(c))
            if (!te->isMultiLine()) te->applyColourToAllText(te->findColour(TextEditor::textColourId), true);
        for (auto * ch : c->getChildren()) recolourTextTree(ch);
    }
    inline void refreshTree (Component * c)
    {
        if (c == nullptr) return;
        applyBgTree(c);
        c->sendLookAndFeelChange();   // (sliders' number boxes, menus... are made again in the new colours)
        recolourTextTree(c);
        c->getProperties().set("twThemeGen", generation());
        c->repaint();
    }
    // checks a few times a second for a window that opened with an older theme's colours
    struct Watcher : private Timer
    {
        Watcher() { startTimer(120); }
        void timerCallback() override
        {
            auto & desk = Desktop::getInstance();
            for (int i = 0; i < desk.getNumComponents(); ++i)
                if (auto * c = desk.getComponent(i))
                    if (c->isShowing() && (int) c->getProperties().getWithDefault("twThemeGen", 0) != generation()) {
                        std::cout << "THEME window recoloured for this theme: " << c->getName().substring(0, 40) << " (" << c->getWidth() << "x" << c->getHeight() << ")" << std::endl;
                        refreshTree(c);
                    }
        }
    };
    inline void startWatching() { static std::unique_ptr<Watcher> w; if (w == nullptr) w = std::make_unique<Watcher>(); }

    // after a theme change: everything registered gets the new colours
    inline void applyRegistered()
    {
        for (auto & sp : registered()) {
            auto * c = sp.getComponent();
            if (c == nullptr) continue;
            if (auto * s = dynamic_cast<DrawableShape*>(c)) applyBg(*s);
            if (auto * lb = dynamic_cast<ListBox*>(c))
                if (lb->getProperties().contains("twListBg"))
                    lb->setColour(ListBox::backgroundColourId, tint(Colour((uint32) (int64) lb->getProperties()["twListBg"])));
            c->repaint();
        }
    }

    // a colour flag under the Connect button in this theme ("" = none). TW152: no theme has one
    // any more (White Christmas, before called Canadian, showed a Canadian flag).
    inline const char * flagSvg() { return ""; }

    // TW162: faint background pictures for the band themes, drawn in code (original designs,
    // not the bands' logos or album covers). Drawn in the main area behind the player rows,
    // kept faint so text stays readable. Other themes draw nothing.

    // TW168: your own background picture (Options > Background picture). Only shown on your
    // screen: it's never sent to anyone or built into SonobusTW. Replaces the theme's picture.
    struct UserPicture { String path; Image image; float opacity = 0.35f; float size = 1.0f;
                         float blur = 0.0f; Image blurred; float blurredFor = -1.0f; };
    // a soft copy of the picture: made smaller, smoothed, then drawn big again (quick, even for photos)
    inline void makeBlurred (UserPicture & p)
    {
        p.blurredFor = p.blur;
        p.blurred = {};
        if (!p.image.isValid() || p.blur <= 0.0f) return;
        const float k = 1.0f + p.blur * 15.0f;   // up to 16 times smaller
        Image smallImage = p.image.rescaled(jmax(4, roundToInt(p.image.getWidth() / k)), jmax(4, roundToInt(p.image.getHeight() / k)), Graphics::highResamplingQuality);
        smallImage = smallImage.convertedToFormat(Image::ARGB);
        ImageConvolutionKernel kernel(5);
        kernel.createGaussianBlur(1.6f);
        Image out(Image::ARGB, smallImage.getWidth(), smallImage.getHeight(), true);
        kernel.applyToImage(out, smallImage, smallImage.getBounds());
        p.blurred = out;
    }
    inline UserPicture & userPicture() { static UserPicture p; return p; }
    inline void setUserPicture (const String & path, float opacity, float size = 1.0f, float blur = 0.0f)
    {
        auto & p = userPicture();
        p.opacity = jlimit(0.0f, 1.0f, opacity);
        p.size = jlimit(0.25f, 2.0f, size);
        p.blur = jlimit(0.0f, 1.0f, blur);
        if (path == p.path) { if (p.blurredFor != p.blur) makeBlurred(p); return; }
        p.path = path;
        p.image = {};
        if (path.isEmpty()) return;
        const File f(path);
        if (!f.existsAsFile()) return;
        Image im = ImageFileFormat::loadFrom(f);
        if (!im.isValid()) return;
        const int maxSide = 2400;   // a huge photo is made smaller once, so drawing stays quick
        if (jmax(im.getWidth(), im.getHeight()) > maxSide) {
            const float k = maxSide / (float) jmax(im.getWidth(), im.getHeight());
            im = im.rescaled(jmax(1, roundToInt(im.getWidth() * k)), jmax(1, roundToInt(im.getHeight() * k)), Graphics::highResamplingQuality);
        }
        p.image = im;
        makeBlurred(p);
    }
    inline bool hasUserPicture() { return userPicture().image.isValid(); }

    inline bool hasArt()
    {
        if (hasUserPicture()) return true;
        const String id = current().id;
        return id == "rush" || id == "beatles" || id == "milesdavis" || id == "metallica" || id == "u2" || id == "stevie"
            || id == "christmas" || id == "ledzeppelin" || id == "jazzlabel";   // TW246; TW256; TW257
    }

    // how strong the Miles Davis photo shadow is (1 = normal)
    inline float & milesShadow() { static float k = 0.55f; return k; }

    inline void drawArtUncached (Graphics & g, juce::Rectangle<float> r)
    {
        if (!hasArt() || r.isEmpty()) return;
        const String id = current().id;
        Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(r.toNearestInt());
        if (hasUserPicture()) {
            // Picture size (TW168): 100% fills the area (trimmed at the edges, not stretched);
            // smaller shrinks it toward the whole picture showing (at 25%); bigger zooms in (up to 200%).
            // Picture strength: how see-through it is.
            const auto & up = userPicture();
            const float iw = (float) up.image.getWidth(), ih = (float) up.image.getHeight();
            const float fill = jmax(r.getWidth() / iw, r.getHeight() / ih);
            const float fit  = jmin(r.getWidth() / iw, r.getHeight() / ih);
            const float sc = up.size >= 1.0f ? fill * up.size
                                             : fit + (fill - fit) * (up.size - 0.25f) / 0.75f;
            const auto c = r.getCentre();
            g.setOpacity(up.opacity);
            // Picture blur: the soft copy, stretched back to the same size
            const Image & im = up.blurred.isValid() ? up.blurred : up.image;
            const float bk = iw / (float) im.getWidth(), bk2 = ih / (float) im.getHeight();
            g.setImageResamplingQuality(Graphics::highResamplingQuality);
            g.drawImageTransformed(im, AffineTransform::scale(sc * bk, sc * bk2).translated(c.x - iw * sc * 0.5f, c.y - ih * sc * 0.5f));
            return;
        }
        const float w = r.getWidth(), h = r.getHeight();
        const float s = jmin(w, h);
        Random rnd(2112);

        if (id == "rush") {
            // TW205: like the 2112 cover - a black sky full of small stars, and a red star in a circle on the right
            const int count = jlimit(180, 1000, (int) (w * h / 1400.0f));
            for (int i = 0; i < count; ++i) {
                const float x = r.getX() + rnd.nextFloat() * w, y = r.getY() + rnd.nextFloat() * h;
                const float depth = rnd.nextFloat();
                const float sz = 0.6f + depth * depth * 1.6f;              // most tiny, a few bigger
                const float a = 0.12f + depth * 0.5f;                     // nearer ones brighter
                const Colour tint = rnd.nextFloat() < 0.15f ? Colour(0xffffd8d0) : (rnd.nextFloat() < 0.15f ? Colour(0xffd8e4ff) : Colours::white);
                if (depth > 0.93f) {   // a soft glow round the brightest
                    g.setGradientFill(ColourGradient(tint.withAlpha(0.18f), x, y, tint.withAlpha(0.0f), x + sz * 4.0f, y, true));
                    g.fillEllipse(x - sz * 4.0f, y - sz * 4.0f, sz * 8.0f, sz * 8.0f);
                }
                g.setColour(tint.withAlpha(a));
                g.fillEllipse(x - sz * 0.5f, y - sz * 0.5f, sz, sz);
            }
            // the emblem: a red five-pointed star inside a circle, softly glowing - TW206: tilted back (in perspective,
            // like a disc leaning away: flatter, and its top a little narrower and farther off than its bottom)
            const Point<float> c(r.getRight() - jmin(w * 0.22f, 260.0f), r.getY() + jmin(h * 0.45f, 260.0f));
            const float rad = jlimit(45.0f, 120.0f, s * 0.22f);
            // TW239: drawn once into a half-size picture, blurred, then stretched back: soft and glowing like the cover's star
            // (test copies: TW_RUSH_BLUR sets the blur, 0 = sharp as before)
            static const float blurSetting = SystemStats::getEnvironmentVariable("TW_RUSH_BLUR", {}).isNotEmpty()
                                           ? SystemStats::getEnvironmentVariable("TW_RUSH_BLUR", {}).getFloatValue() : 1.0f;
            auto drawEmblem = [rad] (Graphics & eg, Point<float> ec) {
                const float tilt = MathConstants<float>::pi * 0.25f;        // 45 degrees back
                const float cosT = std::cos(tilt), sinT = std::sin(tilt), dist = rad * 3.2f;
                auto tilted = [&] (const Path & flat) {
                    Path out;
                    for (PathFlatteningIterator it (flat, {}, 0.3f); it.next();) {
                        auto map = [&] (float x, float y) {
                            const float k = dist / (dist - y * sinT);          // top (y < 0) farther: smaller
                            return Point<float>(ec.x + x * k, ec.y + y * cosT * k);
                        };
                        const auto p1 = map(it.x1, it.y1), p2 = map(it.x2, it.y2);
                        if (it.subPathIndex == 0 || out.isEmpty()) out.startNewSubPath(p1);
                        out.lineTo(p2);
                        if (it.closesSubPath) out.closeSubPath();
                    }
                    return out;
                };
                eg.setGradientFill(ColourGradient(Colour(0xffff3020).withAlpha(0.09f), ec.x, ec.y, Colour(0xffff3020).withAlpha(0.0f), ec.x + rad * 1.8f, ec.y, true));
                eg.fillEllipse(ec.x - rad * 1.8f, ec.y - rad * 1.8f * cosT, rad * 3.6f, rad * 3.6f * cosT);
                Path ring; ring.addEllipse(-rad, -rad, rad * 2, rad * 2);
                const Path ringPath = tilted(ring);
                eg.setColour(Colour(0xffd01a22).withAlpha(0.92f));
                eg.strokePath(ringPath, PathStrokeType(5.5f));   // TW242: thicker, so it shows through the blur
                Path flatStar; flatStar.addStar({}, 5, rad * 0.38f, rad * 0.95f, 0.0f);   // one point up, like the cover
                const Path star = tilted(flatStar);
                const auto sb = star.getBounds();
                // TW239: hollow - only a glowing red edge, like the cover's star
                eg.setGradientFill(ColourGradient(Colour(0xffff6a4a).withAlpha(0.95f), ec.x, sb.getY(), Colour(0xffc8141e).withAlpha(0.95f), ec.x, sb.getBottom(), false));
                eg.strokePath(star, PathStrokeType(5.5f, PathStrokeType::mitered));
                // TW239b: slightly on fire - little flame tongues rising off the red lines, and a hot orange core
                Random fr(2112);
                auto flames = [&] (const Path & p, int n) {
                    const float total = p.getLength();
                    for (int i = 0; i < n; ++i) {
                        const auto pt = p.getPointAlongPath(total * (i + fr.nextFloat() * 0.7f) / (float) n);
                        const float hgt = rad * (0.07f + fr.nextFloat() * 0.14f), wdt = rad * (0.018f + fr.nextFloat() * 0.02f);
                        const float sway = (fr.nextFloat() - 0.5f) * hgt * 0.7f;
                        Path f;
                        f.startNewSubPath(pt.x - wdt, pt.y);
                        f.quadraticTo(pt.x - wdt * 0.7f + sway * 0.3f, pt.y - hgt * 0.55f, pt.x + sway, pt.y - hgt);
                        f.quadraticTo(pt.x + wdt * 0.7f + sway * 0.3f, pt.y - hgt * 0.55f, pt.x + wdt, pt.y);
                        f.closeSubPath();
                        const bool hot = fr.nextFloat() < 0.25f;
                        eg.setGradientFill(ColourGradient(Colour(hot ? 0xffffa030 : 0xffff3a18).withAlpha(0.62f), pt.x, pt.y,
                                                          Colour(0xffffd070).withAlpha(0.0f), pt.x + sway, pt.y - hgt, false));
                        eg.fillPath(f);
                    }
                };
                flames(ringPath, 80);
                flames(star, 90);
                eg.setColour(Colour(0xffff4a24).withAlpha(0.6f));
                eg.strokePath(ringPath, PathStrokeType(2.0f));
                eg.strokePath(star, PathStrokeType(2.0f, PathStrokeType::mitered));
            };
            if (blurSetting <= 0.0f) drawEmblem(g, c);
            else {
                static Image soft;
                static float softRad = -1.0f;
                const float pad = rad * 2.1f, k = 2.0f;   // the picture: half size, with room round it for the blur to spread
                if (!soft.isValid() || softRad != rad) {
                    const int side = (int) std::ceil(pad * 2.0f / k);
                    Image im(Image::ARGB, side, side, true);
                    { Graphics ig(im); ig.addTransform(AffineTransform::scale(1.0f / k)); drawEmblem(ig, { pad, pad }); }
                    ImageConvolutionKernel kern(9);
                    kern.createGaussianBlur(jlimit(0.5f, 7.0f, rad * 0.012f * blurSetting));   // light: about 3 px at full size
                    Image out(Image::ARGB, side, side, true);
                    kern.applyToImage(out, im, im.getBounds());
                    soft = out; softRad = rad;
                }
                g.setImageResamplingQuality(Graphics::highResamplingQuality);
                // TW242: the blur spreads the lines thin, so the glow goes on twice, with a faint sharp copy on top
                g.drawImageTransformed(soft, AffineTransform::scale(k).translated(c.x - pad, c.y - pad));
                g.drawImageTransformed(soft, AffineTransform::scale(k).translated(c.x - pad, c.y - pad));
                g.beginTransparencyLayer(0.18f);
                drawEmblem(g, c);
                g.endTransparencyLayer();
            }
        }
        else if (id == "milesdavis") {
            // TW212: like the Kind of Blue cover - a warm dark photo lit from the lower left (where Miles and his
            // trumpet are), a hint of his blue-grey suit, and the steel-blue title with the band list at the top right
            auto glow = [&] (float fx, float fy, float fr, Colour col, float alpha) {
                const float cx = r.getX() + fx * w, cy = r.getY() + fy * h, rr = fr * std::hypot(w, h);
                g.setGradientFill(ColourGradient(col.withAlpha(alpha), cx, cy, col.withAlpha(0.0f), cx + rr, cy, true));
                g.fillRect(r);
            };
            glow(0.22f, 0.62f, 0.55f, Colour(0xff8a7a5a), 0.16f);   // the warm light on Miles
            glow(0.28f, 0.48f, 0.22f, Colour(0xffb8a98a), 0.07f);   // his face
            glow(0.04f, 1.00f, 0.35f, Colour(0xff4f6f6c), 0.20f);   // the blue-grey suit, bottom left
            // the shadow of Miles Davis in a suit, playing, on the left (made from a public-domain 1947 photo
            // by William P. Gottlieb, Library of Congress - see Source/art/trumpeter-SOURCE.txt): the darker the
            // photo, the deeper the shadow, faded out at the edges; its brightest spots catch a little light
            {
                struct Layers { Image shade, light; };
                static const Layers layers = [] {
                    Layers l;
                    const Image src = ImageCache::getFromMemory(BinaryData::trumpeter_jpg, BinaryData::trumpeter_jpgSize);
                    const int iw = src.getWidth(), ih = src.getHeight();
                    l.shade = Image(Image::ARGB, iw, ih, true);
                    l.light = Image(Image::ARGB, iw, ih, true);
                    const Image::BitmapData in(src, Image::BitmapData::readOnly);
                    Image::BitmapData sh(l.shade, Image::BitmapData::writeOnly), li(l.light, Image::BitmapData::writeOnly);
                    for (int y = 0; y < ih; ++y)
                        for (int x = 0; x < iw; ++x) {
                            const float dx = ((float) x / iw - 0.45f) / 0.62f, dy = ((float) y / ih - 0.55f) / 0.72f;
                            float m = jlimit(0.0f, 1.0f, (1.0f - std::sqrt(dx * dx + dy * dy)) / 0.40f);
                            m = m * m * (3.0f - 2.0f * m);                                     // soft edge
                            const float lum = in.getPixelColour(x, y).getBrightness();
                            sh.setPixelColour(x, y, Colour(0xff04070b).withAlpha(std::pow(1.0f - lum, 1.5f) * m));
                            li.setPixelColour(x, y, Colour(0xffd8d2bc).withAlpha(jmax(0.0f, lum - 0.86f) * 2.2f * m));
                        }
                    return l;
                }();
                const float aspect = (float) layers.shade.getWidth() / (float) layers.shade.getHeight();
                float ph = h * 0.86f, pw = ph * aspect;
                if (pw > w * 0.62f) { pw = w * 0.62f; ph = pw / aspect; }
                const juce::Rectangle<float> dest(r.getX() - pw * 0.04f, r.getBottom() - ph, pw, ph);
                g.setImageResamplingQuality(Graphics::highResamplingQuality);
                const float k = milesShadow();
                g.setOpacity(jmin(1.0f, 0.80f * k));
                g.drawImage(layers.shade, dest, RectanglePlacement::stretchToFit);
                g.setOpacity(jmin(1.0f, 0.30f * k));
                g.drawImage(layers.light, dest, RectanglePlacement::stretchToFit);
                g.setOpacity(1.0f);
            }
            // top right: the steel-blue title and the band list under it
            {
                const float bw = jlimit(90.0f, 190.0f, w * 0.18f);
                const float x = r.getRight() - bw - jmin(40.0f, w * 0.04f), y = r.getY() + jmin(30.0f, h * 0.05f);
                g.setColour(Colour(0xff6fa0bf).withAlpha(0.45f));
                g.fillRoundedRectangle(x, y, bw * 0.75f, 4.0f, 2.0f);
                const float lens[] = { 0.95f, 0.55f, 0.5f, 0.6f, 0.45f, 0.55f };
                g.setColour(Colour(0xffeeeadf).withAlpha(0.10f));
                for (int i = 0; i < 6; ++i)
                    g.fillRect(x, y + 14.0f + i * 7.0f, bw * lens[i] * 0.8f, 1.5f);
            }
        }
        else if (id == "metallica") {
            // TW241: like the "Black Album" cover - nearly black, with a coiled snake outlined in dark grey in the
            // bottom right, rearing up to strike (left)
            const Colour grey(0xff545454), black(0xff0b0b0b);
            const float S = jmin(h * 0.42f, w * 0.22f, 260.0f);   // TW242: smaller
            const float cx = r.getRight() - S * 0.62f, by = r.getBottom() - S * 0.06f;
            const float W = jmax(5.0f, S * 0.065f), line = jmax(1.2f, W * 0.2f);   // the body's width, its outline
            auto body = [&] (const Path & p, float wd) {   // a grey outline with black inside (back to front, so coils overlap)
                g.setColour(grey.withAlpha(0.75f));
                g.strokePath(p, PathStrokeType(wd, PathStrokeType::curved, PathStrokeType::rounded));
                g.setColour(black);
                g.strokePath(p, PathStrokeType(jmax(1.0f, wd - line * 2.0f), PathStrokeType::curved, PathStrokeType::rounded));
            };
            // the tail, behind the bottom coil, flicking out to the right
            {
                Path t;
                t.startNewSubPath(cx + S * 0.1f, by - S * 0.03f);
                t.quadraticTo(cx + S * 0.36f, by + S * 0.0f, cx + S * 0.44f, by - S * 0.1f);
                body(t, W * 0.6f);
            }
            // the coils, bottom to top, each a little smaller; drawn as back half then front half
            float topY = by;
            for (int i = 0; i < 4; ++i) {
                const float rx = S * (0.29f - i * 0.045f), ry = rx * 0.4f;
                const float ccx = cx + (i % 2 == 0 ? 0.0f : S * 0.02f);
                const float cy = by - S * 0.07f - i * S * 0.12f;
                Path back, front;
                back.addCentredArc(ccx, cy, rx, ry, 0.0f, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, true);
                front.addCentredArc(ccx, cy, rx, ry, 0.0f, MathConstants<float>::halfPi, MathConstants<float>::pi * 1.5f, true);
                body(back, W);
                body(front, W);
                topY = cy;
            }
            // the neck rises from the top coil in an S, and the head faces left with its jaws open
            const float tr = S * (0.29f - 3 * 0.045f);
            const Point<float> head(cx - S * 0.3f, topY - S * 0.36f);
            {
                Path n;
                n.startNewSubPath(cx - tr * 0.6f, topY - tr * 0.3f);
                n.cubicTo(cx - tr * 0.1f, topY - S * 0.16f, cx + S * 0.14f, topY - S * 0.22f, cx + S * 0.0f, topY - S * 0.33f);
                n.quadraticTo(cx - S * 0.1f, topY - S * 0.4f, head.x + S * 0.1f, head.y);
                body(n, W * 0.9f);
            }
            {
                const float hl = S * 0.16f, hw = W * 1.5f;
                Path hd;   // the head: a rounded wedge pointing left, the mouth a gap in it
                hd.startNewSubPath(head.x + hl * 0.7f, head.y - hw * 0.5f);
                hd.quadraticTo(head.x + hl * 0.1f, head.y - hw * 0.9f, head.x - hl * 0.45f, head.y - hw * 0.75f);   // upper jaw
                hd.lineTo(head.x - hl * 0.05f, head.y - hw * 0.05f);
                hd.lineTo(head.x - hl * 0.4f, head.y + hw * 0.6f);                                                   // lower jaw
                hd.quadraticTo(head.x + hl * 0.2f, head.y + hw * 0.7f, head.x + hl * 0.7f, head.y + hw * 0.45f);
                hd.closeSubPath();
                g.setColour(black); g.fillPath(hd);
                g.setColour(grey.withAlpha(0.75f)); g.strokePath(hd, PathStrokeType(line, PathStrokeType::curved, PathStrokeType::rounded));
                g.fillEllipse(head.x + hl * 0.2f, head.y - hw * 0.45f, line * 1.8f, line * 1.8f);   // the eye
                Path tongue;   // forked
                tongue.startNewSubPath(head.x - hl * 0.05f, head.y);
                tongue.lineTo(head.x - hl * 0.55f, head.y + hw * 0.05f);
                tongue.lineTo(head.x - hl * 0.75f, head.y - hw * 0.25f);
                tongue.startNewSubPath(head.x - hl * 0.55f, head.y + hw * 0.05f);
                tongue.lineTo(head.x - hl * 0.75f, head.y + hw * 0.3f);
                g.strokePath(tongue, PathStrokeType(line * 0.8f));
            }
        }
        else if (id == "beatles") {
            // TW244: like the Abbey Road cover - a pale sky, dark trees on both sides, a road running off into the
            // distance, the zebra crossing across the bottom and four small figures walking over it (drawn, soft)
            const Colour sky(0xff86becb), tree(0xff1f2a21), road(0xff1d1e1b), stripe(0xffcdc3ac);
            const float horizonY = r.getY() + h * 0.42f;
            const Point<float> vp(r.getCentreX() + w * 0.04f, horizonY);
            g.setGradientFill(ColourGradient(sky.withAlpha(0.42f), 0, r.getY(), sky.withAlpha(0.22f), 0, horizonY, false));
            g.fillRect(r.withBottom(horizonY));
            // pavements, then the road (wide at the bottom, a point at the horizon)
            g.setColour(Colour(0xff8a8676).withAlpha(0.22f));
            g.fillRect(r.withTop(horizonY));
            Path rd;
            rd.startNewSubPath(vp.x - w * 0.01f, horizonY);
            rd.lineTo(vp.x + w * 0.01f, horizonY);
            rd.lineTo(r.getRight() + w * 0.05f, r.getBottom());
            rd.lineTo(r.getX() - w * 0.1f, r.getBottom());
            rd.closeSubPath();
            g.setColour(road.withAlpha(0.92f));   // TW244c: near-black asphalt
            g.fillPath(rd);
            // the dashed middle line
            g.setColour(stripe.withAlpha(0.35f));
            for (int i = 0; i < 9; ++i) {
                const float t0 = std::pow(i / 9.0f, 1.6f), t1 = std::pow((i + 0.45f) / 9.0f, 1.6f);
                const float y0 = horizonY + (r.getBottom() - horizonY) * t0 * 0.72f, y1 = horizonY + (r.getBottom() - horizonY) * t1 * 0.72f;
                const float x0 = vp.x + (r.getCentreX() - w * 0.06f - vp.x) * t0, x1 = vp.x + (r.getCentreX() - w * 0.06f - vp.x) * t1;
                g.drawLine(x0, y0, x1, y1, 1.0f + t1 * 3.0f);
            }
            // TW244c: buildings behind the trees - a brick block of flats top right, paler ones further down the road
            {
                g.beginTransparencyLayer(0.62f);
                const Colour brick(0xff7a4a36), pale(0xffb9ae98), win(0xffd8cfb8);
                auto block = [&] (juce::Rectangle<float> b, Colour c, int rows, int cols) {
                    g.setColour(c);
                    g.fillRect(b);
                    g.setColour(c.darker(0.35f));
                    g.fillRect(b.withHeight(jmax(2.0f, b.getHeight() * 0.025f)));   // the roof line
                    g.setColour(win.withAlpha(0.55f));
                    const float cw = b.getWidth() / cols, rh = b.getHeight() / rows;
                    for (int ro = 0; ro < rows; ++ro)
                        for (int co = 0; co < cols; ++co)
                            g.fillRect(b.getX() + cw * (co + 0.3f), b.getY() + rh * (ro + 0.28f), cw * 0.4f, rh * 0.42f);
                };
                block({ r.getRight() - w * 0.2f, r.getY() + h * 0.02f, w * 0.2f, horizonY - r.getY() - h * 0.02f }, brick, 7, 6);
                {   // its rounded corner tower
                    const juce::Rectangle<float> tw(r.getRight() - w * 0.245f, r.getY() + h * 0.06f, w * 0.06f, horizonY - r.getY() - h * 0.06f);
                    g.setGradientFill(ColourGradient(brick.brighter(0.15f), tw.getX(), 0, brick.darker(0.3f), tw.getRight(), 0, false));
                    g.fillRect(tw);
                    g.setColour(win.withAlpha(0.5f));
                    for (int ro = 0; ro < 6; ++ro)
                        g.fillRect(tw.getX() + tw.getWidth() * 0.3f, tw.getY() + tw.getHeight() * (ro + 0.28f) / 6.0f, tw.getWidth() * 0.4f, tw.getHeight() * 0.07f);
                }
                block({ vp.x + w * 0.06f, horizonY - h * 0.13f, w * 0.09f, h * 0.13f }, pale, 4, 4);
                block({ vp.x + w * 0.015f, horizonY - h * 0.06f, w * 0.04f, h * 0.06f }, pale.darker(0.1f), 3, 3);
                block({ vp.x - w * 0.12f, horizonY - h * 0.07f, w * 0.08f, h * 0.07f }, pale.darker(0.05f), 3, 5);
                g.endTransparencyLayer();
            }
            // trees: big soft masses on the left, smaller ones on the right getting smaller toward the horizon
            Path trees;
            for (int i = 0; i < 26; ++i) {
                const float t = rnd.nextFloat();
                const float x = r.getX() + t * (vp.x - r.getX()) * 0.92f, rr = (1.0f - t * 0.8f) * jmin(w, h) * (0.16f + rnd.nextFloat() * 0.1f);
                trees.addEllipse(x - rr, horizonY - rr * (1.6f + rnd.nextFloat()) , rr * 2.0f, rr * 2.2f);
            }
            for (int i = 0; i < 20; ++i) {
                const float t = rnd.nextFloat();
                const float x = r.getRight() - t * (r.getRight() - vp.x) * 0.9f, rr = (1.0f - t * 0.85f) * jmin(w, h) * (0.11f + rnd.nextFloat() * 0.08f);
                trees.addEllipse(x - rr, horizonY - rr * (1.5f + rnd.nextFloat()), rr * 2.0f, rr * 2.1f);
            }
            {   // TW244d: bushes along the bottoms of the paler buildings on both sides of the road
                auto hedge = [&] (float x0, float x1, float topY) {
                    const int n = jmax(2, roundToInt((x1 - x0) / (w * 0.014f)));
                    for (int i = 0; i <= n; ++i) {
                        const float x = x0 + (x1 - x0) * i / n, ry = (horizonY - topY) * (0.85f + 0.2f * ((i * 7) % 3) / 2.0f);
                        trees.addEllipse(x - w * 0.016f, horizonY - ry, w * 0.032f, ry * 1.6f);
                    }
                };
                hedge(vp.x - w * 0.13f, vp.x - w * 0.025f, horizonY - h * 0.045f);   // the left building
                hedge(vp.x + w * 0.03f, vp.x + w * 0.16f, horizonY - h * 0.065f);    // the two on the right
            }
            {   // TW244c: the trees hide the buildings - under the tree shapes, paint the plain sky and pavement back first
                Graphics::ScopedSaveState keep(g);
                g.reduceClipRegion(trees);
                g.setColour(tint(Colours::black));
                g.fillRect(r);
                g.setGradientFill(ColourGradient(sky.withAlpha(0.42f), 0, r.getY(), sky.withAlpha(0.22f), 0, horizonY, false));
                g.fillRect(r.withBottom(horizonY));
                g.setColour(Colour(0xff8a8676).withAlpha(0.22f));
                g.fillRect(r.withTop(horizonY));
                g.setColour(road.withAlpha(0.92f));
                g.fillPath(rd);
            }
            g.setColour(tree.withAlpha(0.72f));
            g.fillPath(trees);
            // TW244c: parked cars down both sides, getting smaller toward the horizon; the first on the left is a white VW Beetle
            {
                const float gH = r.getBottom() - horizonY;
                auto roadL = [&] (float t) { return (vp.x - w * 0.01f) + ((r.getX() - w * 0.1f) - (vp.x - w * 0.01f)) * t; };
                auto roadR = [&] (float t) { return (vp.x + w * 0.01f) + ((r.getRight() + w * 0.05f) - (vp.x + w * 0.01f)) * t; };
                const Colour glass(0xff2c3438), chrome(0xffb8b8bc);
                auto car = [&] (float cx, float t, Colour c, bool tall) {          // a plain car seen from the front
                    const float s = t * w * 0.15f, gy = horizonY + gH * t;
                    g.setColour(Colour(0xff0c0c0c));
                    g.fillRect(cx - s * 0.44f, gy - s * 0.1f, s * 0.14f, s * 0.1f);
                    g.fillRect(cx + s * 0.3f, gy - s * 0.1f, s * 0.14f, s * 0.1f);
                    const float bodyH = s * 0.3f, cabH = s * (tall ? 0.38f : 0.26f);
                    g.setColour(c);
                    g.fillRoundedRectangle(cx - s * 0.5f, gy - s * 0.08f - bodyH, s, bodyH, s * 0.05f);
                    Path cab;
                    const float cy0 = gy - s * 0.08f - bodyH;
                    cab.startNewSubPath(cx - s * 0.42f, cy0);
                    cab.lineTo(cx - s * (tall ? 0.38f : 0.32f), cy0 - cabH);
                    cab.lineTo(cx + s * (tall ? 0.38f : 0.32f), cy0 - cabH);
                    cab.lineTo(cx + s * 0.42f, cy0);
                    cab.closeSubPath();
                    g.fillPath(cab);
                    g.setColour(glass);
                    g.fillPath(cab, AffineTransform::scale(0.82f, 0.72f, cx, cy0 - cabH * 0.05f));
                    g.setColour(chrome.withAlpha(0.8f));
                    g.fillRect(cx - s * 0.48f, gy - s * 0.12f, s * 0.96f, jmax(1.0f, s * 0.035f));   // bumper
                    g.setColour(Colour(0xffece6c8));
                    g.fillEllipse(cx - s * 0.4f, cy0 + bodyH * 0.25f, s * 0.11f, s * 0.11f);         // headlights
                    g.fillEllipse(cx + s * 0.29f, cy0 + bodyH * 0.25f, s * 0.11f, s * 0.11f);
                };
                g.beginTransparencyLayer(0.85f);
                // far ones first, so the nearer ones sit in front
                car(roadL(0.08f) + w * 0.012f, 0.08f, Colour(0xff8c8f93), false);
                car(roadL(0.14f) + w * 0.016f, 0.14f, Colour(0xffd6d2c6), false);
                car(roadL(0.22f) + w * 0.022f, 0.22f, Colour(0xffe4e0d6), false);
                car(roadR(0.07f) - w * 0.011f, 0.07f, Colour(0xff6c5a4a), false);
                car(roadR(0.11f) - w * 0.015f, 0.11f, Colour(0xffa9a59a), false);
                car(roadR(0.16f) - w * 0.02f, 0.16f, Colour(0xff4d5a66), false);
                car(roadR(0.22f) - w * 0.026f, 0.22f, Colour(0xffc9c3b2), false);
                car(roadR(0.36f) - w * 0.04f, 0.36f, Colour(0xff151515), true);    // the black taxi
                {   // the white VW Beetle, from the front: round fenders with the lamps on top, a curved bonnet, a domed roof
                    const float t = 0.42f, s = t * w * 0.17f, gy = horizonY + gH * t;
                    const float cx = roadL(t) + s * 0.62f;
                    const Colour vw(0xffeae6dc), shade(0xffbdb8ab);
                    g.setColour(Colour(0xff0c0c0c));                                  // tyres
                    g.fillRoundedRectangle(cx - s * 0.46f, gy - s * 0.16f, s * 0.15f, s * 0.16f, s * 0.03f);
                    g.fillRoundedRectangle(cx + s * 0.31f, gy - s * 0.16f, s * 0.15f, s * 0.16f, s * 0.03f);
                    Path roof;                                                        // the domed cabin
                    roof.addEllipse(cx - s * 0.36f, gy - s * 0.86f, s * 0.72f, s * 0.6f);
                    g.setColour(vw);
                    g.fillPath(roof);
                    Path screen;                                                      // the windscreen
                    screen.addRoundedRectangle(cx - s * 0.27f, gy - s * 0.76f, s * 0.54f, s * 0.24f, s * 0.08f);
                    g.setColour(glass);
                    g.fillPath(screen);
                    g.setColour(vw);
                    g.fillRoundedRectangle(cx - s * 0.4f, gy - s * 0.5f, s * 0.8f, s * 0.36f, s * 0.12f);   // the body
                    g.setColour(shade);
                    g.fillEllipse(cx - s * 0.18f, gy - s * 0.52f, s * 0.36f, s * 0.36f);   // the rounded bonnet
                    g.setColour(vw);
                    g.fillEllipse(cx - s * 0.16f, gy - s * 0.54f, s * 0.32f, s * 0.33f);
                    for (int side = -1; side <= 1; side += 2) {                       // fenders with their headlamps
                        const float fx = cx + side * s * 0.36f;
                        g.setColour(shade);
                        g.fillEllipse(fx - s * 0.15f, gy - s * 0.47f, s * 0.3f, s * 0.36f);
                        g.setColour(vw);
                        g.fillEllipse(fx - s * 0.135f, gy - s * 0.49f, s * 0.27f, s * 0.34f);
                        g.setColour(chrome);
                        g.fillEllipse(fx - s * 0.075f, gy - s * 0.46f, s * 0.15f, s * 0.15f);
                        g.setColour(Colour(0xfff4f0dc));
                        g.fillEllipse(fx - s * 0.055f, gy - s * 0.44f, s * 0.11f, s * 0.11f);
                    }
                    g.setColour(chrome);                                              // the bumper with its two overriders
                    g.fillRoundedRectangle(cx - s * 0.5f, gy - s * 0.2f, s, s * 0.05f, s * 0.02f);
                    g.fillRect(cx - s * 0.2f, gy - s * 0.25f, s * 0.03f, s * 0.1f);
                    g.fillRect(cx + s * 0.17f, gy - s * 0.25f, s * 0.03f, s * 0.1f);
                    g.setColour(Colour(0xffe8d070));                                  // a little number plate
                    g.fillRect(cx - s * 0.1f, gy - s * 0.15f, s * 0.2f, s * 0.06f);
                }
                g.endTransparencyLayer();
            }
            // the zebra crossing: off-white bands running toward you, in perspective
            const float cTop = r.getY() + h * 0.76f;
            for (int i = -7; i <= 7; ++i) {
                const float xb = r.getCentreX() + i * w * 0.115f, xt = r.getCentreX() + i * w * 0.085f;
                const float bwB = w * 0.06f, bwT = w * 0.045f;
                Path sp;
                sp.startNewSubPath(xt - bwT * 0.5f, cTop);
                sp.lineTo(xt + bwT * 0.5f, cTop);
                sp.lineTo(xb + bwB * 0.5f, r.getBottom());
                sp.lineTo(xb - bwB * 0.5f, r.getBottom());
                sp.closeSubPath();
                g.setColour(stripe.withAlpha(0.42f));
                g.fillPath(sp);
            }
            // TW244b: across the crossing, left to right: a black drum, a guitar, a left-handed bass, another guitar
            const float fh = jlimit(50.0f, 170.0f, h * 0.3f);
            const float baseY = r.getY() + h * 0.92f;
            auto guitar = [&] (float fx, Colour body, bool lefty, bool bass) {
                // drawn upright around the bottom of its body, then tilted (a left-handed one leans the other way)
                const float u = fh * (bass ? 1.1f : 1.0f);
                const AffineTransform tr = AffineTransform::rotation(lefty ? -0.28f : 0.28f).translated(fx, baseY - u * 0.26f);
                Path bodyP;
                const float lowR = bass ? 0.2f : 0.25f, upR = bass ? 0.15f : 0.19f, upY = bass ? -0.27f : -0.29f;
                bodyP.addEllipse(-lowR * u, -lowR * u, lowR * 2.0f * u, lowR * 2.0f * u);
                bodyP.addEllipse(-upR * u, (upY - upR) * u, upR * 2.0f * u, upR * 2.0f * u);
                bodyP.addRectangle(-upR * 0.75f * u, upY * u, upR * 1.5f * u, -upY * u);   // fills the waist out a little
                Path neck;
                const float neckTop = bass ? -1.05f : -0.9f;
                neck.addRectangle(-0.026f * u, neckTop * u, 0.052f * u, (upY - neckTop) * u);
                neck.addRoundedRectangle(-0.048f * u, (neckTop - 0.13f) * u, 0.096f * u, 0.15f * u, 0.02f * u);   // the headstock
                g.beginTransparencyLayer(0.85f);
                g.setColour(Colour(0xff3a2a1e));
                g.fillPath(neck, tr);
                const bool darkBody = body.getPerceivedBrightness() < 0.2f;   // a black guitar gets a cream edge and pickguard
                g.setColour(darkBody ? Colour(0xffd9d0bb) : Colour(0xff141210));
                g.strokePath(bodyP, PathStrokeType(2.4f), tr);   // the edge (the body's fill covers the inner lines)
                g.setColour(body);
                g.fillPath(bodyP, tr);
                if (bass) {   // a violin bass: a darker sunburst edge
                    g.setColour(Colour(0xff2a160c).withAlpha(0.45f));
                    g.strokePath(bodyP, PathStrokeType(u * 0.03f), tr);
                }
                else {        // a pickguard
                    Path pg;
                    pg.addEllipse(0.02f * u, -0.24f * u, 0.17f * u, 0.26f * u);
                    g.setColour(darkBody ? Colour(0xffd9d0bb).withAlpha(0.6f) : Colour(0xff1a1714).withAlpha(0.55f));
                    g.fillPath(pg, tr);
                }
                Path parts;   // pickups and the bridge
                if (bass) { parts.addRectangle(-0.06f * u, -0.3f * u, 0.12f * u, 0.035f * u); parts.addRectangle(-0.06f * u, -0.13f * u, 0.12f * u, 0.035f * u); }
                else      { parts.addRectangle(-0.075f * u, -0.2f * u, 0.15f * u, 0.04f * u); parts.addRectangle(-0.075f * u, -0.08f * u, 0.15f * u, 0.04f * u); }
                parts.addRectangle(-0.075f * u, 0.06f * u, 0.15f * u, 0.03f * u);
                g.setColour(darkBody ? Colour(0xff9a9a9a).withAlpha(0.8f) : Colour(0xff151515).withAlpha(0.75f));
                g.fillPath(parts, tr);
                Path strings;
                const int n = bass ? 4 : 6;
                for (int k = 0; k < n; ++k) {
                    const float sx = (-0.019f + 0.038f * k / (n - 1)) * u;
                    strings.startNewSubPath(sx, 0.07f * u); strings.lineTo(sx, neckTop * u);
                }
                g.setColour(Colour(0xffe8e2d4).withAlpha(0.45f));
                g.strokePath(strings, PathStrokeType(0.6f), tr);
                g.endTransparencyLayer();
            };
            {   // TW244c: the drum: a bass drum seen three-quarters from the side, its shell in oyster black pearl
                const float D = fh * 0.7f, ew = D * 0.55f, L = D * 0.68f;       // height, the heads' width as seen, shell length
                const float dx = r.getX() + w * 0.19f, cy = baseY - D * 0.5f - D * 0.06f;
                const float xb = dx - L * 0.5f, xf = dx + L * 0.5f;            // centres of the back and front heads
                const juce::Rectangle<float> backE(xb - ew * 0.5f, cy - D * 0.5f, ew, D), frontE(xf - ew * 0.5f, cy - D * 0.5f, ew, D);
                const Colour silver(0xffb4b4b8), silverDim(0xff7c7c82);
                g.beginTransparencyLayer(0.9f);
                g.setColour(silverDim);                                           // the spurs (legs) behind the shell
                g.drawLine(xf - L * 0.05f, cy + D * 0.15f, xf + ew * 0.1f, baseY + D * 0.02f, 2.2f);
                g.drawLine(xb + L * 0.15f, cy + D * 0.15f, xb - ew * 0.2f, baseY + D * 0.02f, 2.2f);
                Path shell;                                                       // the side of the drum, up to the front head
                shell.addEllipse(backE);
                shell.addRectangle(xb, cy - D * 0.5f, L, D);
                g.setColour(Colour(0xff4a4a4f));
                g.fillPath(shell);
                {
                    Graphics::ScopedSaveState keep(g);
                    g.reduceClipRegion(shell);
                    Random pearl(1964);                                           // like Ringo's Ludwig: wavy grey and black bands round the shell
                    const auto sb = shell.getBounds();
                    for (int k = 0; k < 26; ++k) {
                        Path band;
                        const float y0 = sb.getY() + (k + pearl.nextFloat() * 0.6f) / 26.0f * sb.getHeight();
                        const float amp = D * (0.015f + pearl.nextFloat() * 0.03f), ph = pearl.nextFloat() * 6.0f;
                        for (int st = 0; st <= 48; ++st) {
                            const float x = sb.getX() + sb.getWidth() * st / 48.0f;
                            const float y = y0 + amp * std::sin(ph + st * 0.3f) + amp * 0.5f * std::sin(ph * 1.7f + st * 0.75f);
                            if (st == 0) band.startNewSubPath(x, y); else band.lineTo(x, y);
                        }
                        const bool light = pearl.nextFloat() < 0.55f;
                        g.setColour((light ? Colour(0xffc4c4ca) : Colour(0xff0e0e10)).withAlpha(light ? 0.35f + pearl.nextFloat() * 0.3f : 0.6f));
                        g.strokePath(band, PathStrokeType(D * (0.012f + pearl.nextFloat() * 0.03f), PathStrokeType::curved, PathStrokeType::rounded));
                    }
                    ColourGradient round(Colours::black.withAlpha(0.55f), 0.0f, cy - D * 0.5f,   // makes the shell look round
                                         Colours::black.withAlpha(0.6f), 0.0f, cy + D * 0.5f, false);
                    round.addColour(0.28, Colours::white.withAlpha(0.13f));
                    round.addColour(0.5, Colours::transparentBlack);
                    g.setGradientFill(round);
                    g.fillRect(sb);
                }
                auto hoop = [&] (const juce::Rectangle<float> & e, bool wholeRing) {   // a black wooden hoop with silver edges
                    Path ring;
                    if (wholeRing) ring.addEllipse(e);
                    else ring.addCentredArc(e.getCentreX(), e.getCentreY(), e.getWidth() * 0.5f, e.getHeight() * 0.5f, 0.0f,
                                            MathConstants<float>::pi, MathConstants<float>::twoPi, true);
                    g.setColour(silver);
                    g.strokePath(ring, PathStrokeType(D * 0.085f));
                    g.setColour(Colour(0xff121214));
                    g.strokePath(ring, PathStrokeType(D * 0.05f));
                };
                hoop(backE, false);
                {                                                                 // the front head: white, a little shaded
                    ColourGradient head(Colour(0xfff2efe6), frontE.getX() + ew * 0.3f, frontE.getY() + D * 0.25f,
                                        Colour(0xffbdb8ac), frontE.getRight(), frontE.getBottom(), true);
                    g.setGradientFill(head);
                    g.fillEllipse(frontE);
                }
                hoop(frontE, true);
                for (int k = 1; k < 6; ++k) {                                     // tension rods and lugs along the near side
                    const float th = MathConstants<float>::pi * k / 6.0f;          // round the visible side, top to bottom
                    const float yy = cy - std::cos(th) * D * 0.5f * 0.92f;
                    const float off = std::sin(th) * ew * 0.5f;
                    g.setColour(silver);
                    g.drawLine(xf - off - D * 0.02f, yy, xf - off - D * 0.12f, yy, 1.6f);   // front rods
                    g.drawLine(xb - off + D * 0.04f, yy, xb - off + D * 0.14f, yy, 1.6f);   // back rods
                    g.setColour(silverDim);
                    g.fillRoundedRectangle(dx - off - D * 0.04f, yy - D * 0.018f, D * 0.08f, D * 0.036f, D * 0.01f);   // the lug in the middle
                }
                g.endTransparencyLayer();
            }
            guitar(r.getX() + w * 0.4f, Colour(0xff161616), false, false);   // black
            guitar(r.getX() + w * 0.6f, Colour(0xff6b3f22), true, true);     // a violin-shaped sunburst bass, left-handed
            guitar(r.getX() + w * 0.8f, Colour(0xff8e2f2f), false, false);   // cherry red
        }
        else if (id == "christmas") {
            // TW246: mistletoe hanging from the top, and a snowy hill with a decorated Christmas tree in the bottom-right corner
            g.beginTransparencyLayer(0.9f);
            const Colour red(0xffc8102e), gold(0xffe0b040), blue(0xff3b6fb6);
            Path hill;
            auto groundAt = [&] (float x) {                                            // where the hill's snow is at this x
                for (float y = r.getBottom() - h * 0.5f; y < r.getBottom(); y += 1.0f)
                    if (hill.contains(x, y)) return y;
                return r.getBottom();
            };
            {   // a faint far hill, then the snowy hill rising to the right
                Path distantHill;
                distantHill.startNewSubPath(r.getX() + w * 0.35f, r.getBottom() + 2.0f);
                distantHill.cubicTo(r.getX() + w * 0.5f, r.getBottom() - h * 0.1f, r.getX() + w * 0.62f, r.getBottom() - h * 0.16f, r.getX() + w * 0.75f, r.getBottom() - h * 0.13f);
                distantHill.lineTo(r.getX() + w * 0.75f, r.getBottom() + 2.0f);
                distantHill.closeSubPath();
                g.setColour(Colour(0xffdfe8f1));
                g.fillPath(distantHill);
                hill.startNewSubPath(r.getX() + w * 0.48f, r.getBottom() + 2.0f);
                hill.cubicTo(r.getX() + w * 0.7f, r.getBottom() - h * 0.06f, r.getX() + w * 0.8f, r.getBottom() - h * 0.27f, r.getRight() + 2.0f, r.getBottom() - h * 0.28f);
                hill.lineTo(r.getRight() + 2.0f, r.getBottom() + 2.0f);
                hill.closeSubPath();
                g.setGradientFill(ColourGradient(Colour(0xffe8eff6), r.getRight() - w * 0.1f, r.getBottom() - h * 0.28f,
                                                 Colour(0xffc6d6e5), r.getX() + w * 0.62f, r.getBottom(), false));
                g.fillPath(hill);
                g.setColour(Colour(0xffa9bfd2));
                g.strokePath(hill, PathStrokeType(2.0f));
            }
            {   // the Christmas tree on the hill
                const float th = jlimit(90.0f, 320.0f, h * 0.52f), tx = r.getRight() - w * 0.11f;
                const float groundY = groundAt(tx) + th * 0.02f, topY = groundY - th;
                g.setColour(Colour(0xff6b4428));                                       // the trunk, into the snow
                g.fillRect(tx - th * 0.045f, groundY - th * 0.12f, th * 0.09f, th * 0.14f);
                const int tiers = 4;
                Random orn(2512);
                for (int i = 0; i < tiers; ++i) {                                      // the branches, top tier last so it sits in front
                    const int k = tiers - 1 - i;
                    const float t0 = 0.12f + k * 0.2f, t1 = t0 + 0.34f;                // how far down the tier starts and ends
                    const float yTop = topY + th * t0, yBot = jmin(groundY - th * 0.08f, topY + th * t1);
                    const float half = th * (0.12f + k * 0.075f);
                    Path tier;
                    tier.startNewSubPath(tx, yTop);
                    tier.lineTo(tx + half, yBot);
                    const int sc = 4 + k;                                              // a scalloped bottom edge
                    for (int j = 1; j <= sc; ++j) {
                        const float x0 = tx + half - 2.0f * half * (j - 0.5f) / sc, x1 = tx + half - 2.0f * half * j / sc;
                        tier.quadraticTo(x0, yBot + th * 0.035f, x1, yBot);
                    }
                    tier.closeSubPath();
                    g.setGradientFill(ColourGradient(Colour(0xff3a9152), tx - half, yTop, Colour(0xff1f6534), tx + half, yBot, false));
                    g.fillPath(tier);
                    g.setColour(Colours::white.withAlpha(0.9f));                       // snow along the scalloped edge
                    for (int j = 0; j < sc; ++j) {
                        const float xc = tx + half - 2.0f * half * (j + 0.5f) / sc;
                        g.fillEllipse(xc - half / sc * 0.7f, yBot - th * 0.005f, half / sc * 1.4f, th * 0.03f);
                    }
                    Path garland;                                                      // a gold garland swooping across
                    const float gy = yTop + (yBot - yTop) * 0.55f, gHalf = half * 0.55f;
                    garland.startNewSubPath(tx - gHalf, gy - th * 0.03f);
                    garland.quadraticTo(tx, gy + th * 0.06f, tx + gHalf, gy - th * 0.01f);
                    g.setColour(gold.withAlpha(0.85f));
                    g.strokePath(garland, PathStrokeType(jmax(1.5f, th * 0.012f), PathStrokeType::curved, PathStrokeType::rounded));
                    const int nb = 2 + k;                                              // ornaments
                    for (int j = 0; j < nb; ++j) {
                        const float fx = (j + 0.5f) / nb * 2.0f - 1.0f;
                        const float oy = yTop + (yBot - yTop) * (0.6f + orn.nextFloat() * 0.14f);
                        const float ox = tx + fx * half * (oy - yTop) / (yBot - yTop) * 0.8f, orad = th * 0.028f;
                        const Colour oc = (j + k) % 3 == 0 ? red : ((j + k) % 3 == 1 ? gold : blue);
                        g.setColour(oc);
                        g.fillEllipse(ox - orad, oy - orad, orad * 2.0f, orad * 2.0f);
                        g.setColour(Colours::white.withAlpha(0.6f));
                        g.fillEllipse(ox - orad * 0.55f, oy - orad * 0.6f, orad * 0.6f, orad * 0.6f);
                    }
                }
                Path star;                                                             // the gold star on top
                star.addStar({ tx, topY + th * 0.1f }, 5, th * 0.035f, th * 0.085f, 0.0f);
                g.setColour(gold);
                g.fillPath(star);
                g.setColour(Colour(0xffb08020));
                g.strokePath(star, PathStrokeType(1.0f));
                // TW246: presents under the tree, sitting on the snow
                auto present = [&] (float px, float pw, float ph, Colour box, Colour ribbon) {
                    const float by = groundAt(px) + th * 0.015f;
                    const juce::Rectangle<float> b(px - pw * 0.5f, by - ph, pw, ph);
                    g.setColour(box);
                    g.fillRect(b);
                    g.setColour(box.darker(0.25f));
                    g.fillRect(b.withTrimmedLeft(pw * 0.72f));                         // its shaded side
                    g.fillRect(b.withHeight(ph * 0.16f).expanded(pw * 0.04f, 0.0f));  // the lid
                    g.setColour(ribbon);
                    g.fillRect(px - pw * 0.07f, b.getY(), pw * 0.14f, ph);             // ribbon down and across
                    g.fillRect(b.getX() - pw * 0.04f, b.getY() + ph * 0.04f, pw * 1.08f, ph * 0.09f);
                    for (int side = -1; side <= 1; side += 2) {                        // the bow on top
                        Path loop;
                        loop.addEllipse(side < 0 ? -pw * 0.26f : 0.0f, -ph * 0.11f, pw * 0.26f, ph * 0.22f);
                        g.fillPath(loop, AffineTransform::rotation(side * -0.35f).translated(px, b.getY() - ph * 0.04f));
                    }
                };
                const float u = th * 0.15f;
                present(tx - th * 0.25f, u * 1.15f, u * 0.85f, red, gold);
                present(tx + th * 0.17f, u * 0.95f, u * 1.0f, blue, Colours::white);
                present(tx - th * 0.08f, u * 0.75f, u * 0.6f, gold, red);
                present(tx + th * 0.31f, u * 0.7f, u * 0.55f, Colour(0xff2f8a4a), red);
            }
            {   // mistletoe hanging from the top on a red ribbon, with a bow
                const float s = jlimit(60.0f, 150.0f, h * 0.24f), mx = r.getX() + w * 0.13f;
                const float bowY = r.getY() + s * 0.32f, cy = bowY + s * 0.22f;
                g.setColour(red);
                g.drawLine(mx, r.getY(), mx, bowY, jmax(2.0f, s * 0.025f));           // the ribbon
                const Colour leaf(0xff5b9442), leafDark(0xff3f7330);
                for (int k = 0; k < 9; ++k) {                                          // leaves fanning out downward, in pairs
                    const float a = -1.25f + k * (2.5f / 8.0f);                          // angle away from straight down
                    const float len = s * (0.36f + 0.06f * ((k * 5) % 3));
                    const Point<float> dir(std::sin(a), std::cos(a));
                    const Point<float> mid = Point<float>(mx, cy) + dir * (len * 0.55f);
                    Path lf;
                    lf.addEllipse(-len * 0.5f, -s * 0.07f, len, s * 0.14f);
                    const AffineTransform tr = AffineTransform::rotation(std::atan2(dir.y, dir.x)).translated(mid.x, mid.y);
                    g.setColour(k % 2 == 0 ? leaf : leafDark);
                    g.fillPath(lf, tr);
                    g.setColour(Colour(0xff2f5a24).withAlpha(0.7f));                   // its vein
                    Path vein; vein.startNewSubPath(-len * 0.45f, 0); vein.lineTo(len * 0.4f, 0);
                    g.strokePath(vein, PathStrokeType(1.0f), tr);
                }
                Random b(25);                                                          // the white berries in the middle
                for (int k = 0; k < 7; ++k) {
                    const float bx = mx + (b.nextFloat() - 0.5f) * s * 0.22f, by = cy + s * 0.04f + (b.nextFloat() - 0.3f) * s * 0.16f, br = s * 0.045f;
                    g.setColour(Colour(0xfff7f5ec));
                    g.fillEllipse(bx - br, by - br, br * 2.0f, br * 2.0f);
                    g.setColour(Colour(0xffb8b4a6));
                    g.drawEllipse(bx - br, by - br, br * 2.0f, br * 2.0f, 0.8f);
                }
                for (int side = -1; side <= 1; side += 2) {                            // the bow: two loops and two tails
                    Path loop;
                    loop.addEllipse(side < 0 ? -s * 0.2f : 0.0f, -s * 0.06f, s * 0.2f, s * 0.12f);
                    g.setColour(red);
                    g.fillPath(loop, AffineTransform::rotation(side * -0.25f).translated(mx, bowY));
                    g.setColour(red.darker(0.3f));
                    g.strokePath(loop, PathStrokeType(1.0f), AffineTransform::rotation(side * -0.25f).translated(mx, bowY));
                    Path tail;
                    tail.startNewSubPath(mx, bowY);
                    tail.lineTo(mx + side * s * 0.1f, bowY + s * 0.2f);
                    tail.lineTo(mx + side * s * 0.05f, bowY + s * 0.19f);
                    tail.closeSubPath();
                    g.setColour(red);
                    g.fillPath(tail);
                }
                g.setColour(red.darker(0.2f));
                g.fillEllipse(mx - s * 0.035f, bowY - s * 0.035f, s * 0.07f, s * 0.07f);   // the knot
            }
            g.endTransparencyLayer();
        }
        else if (id == "stevie") {
            // TW243: like Songs in the Key of Life - wavy, uneven rings rippling out from a glowing centre (right of
            // middle), getting lighter inward; soft, muted colours so it's easy on the eyes
            const Point<float> c(r.getRight() - w * 0.27f, r.getCentreY());
            const float maxR = std::hypot(jmax(c.x - r.getX(), r.getRight() - c.x), h) * 0.95f;
            const int rings = 16;
            for (int i = 0; i < rings; ++i) {
                const float t = (float) i / (float) (rings - 1);          // 0 outside .. 1 centre
                const float R = maxR * (1.0f - t * 0.94f);
                const float k1 = 5.0f + rnd.nextInt(5), k2 = 11.0f + rnd.nextInt(7), ph1 = rnd.nextFloat() * 6.28f, ph2 = rnd.nextFloat() * 6.28f;
                Path ring;
                for (int s = 0; s <= 180; ++s) {
                    const float a = s / 180.0f * MathConstants<float>::twoPi;
                    const float rr = R * (1.0f + 0.045f * std::sin(k1 * a + ph1) + 0.02f * std::sin(k2 * a + ph2));
                    const Point<float> p(c.x + std::cos(a) * rr, c.y + std::sin(a) * rr * 0.92f);
                    if (s == 0) ring.startNewSubPath(p); else ring.lineTo(p);
                }
                ring.closeSubPath();
                // each ring its own band (drawn over the last): red, orange, gold in turn - darker outside, lighter inward
                const Colour band[] = { Colour(0xffa8443a), Colour(0xffc46a44), Colour(0xffcf9a5a) };
                const Colour col = band[i % 3].interpolatedWith(Colour(0xfff0d2a8), t * t * 0.6f).darker(0.95f * (1.0f - t));
                g.setColour(col.withAlpha(0.9f));
                g.fillPath(ring);
                g.setColour(Colour(0xff2a120e).withAlpha(0.25f));   // a thin darker edge on each ring, like the cover's shading
                g.strokePath(ring, PathStrokeType(2.0f));
            }
            // TW243b: in the middle, his face (a 1975 photo, UCLA Library, CC BY 4.0 - see Source/art/stevie-1975-SOURCE.txt)
            // on white, fading out to white at the edges, like the portrait at the centre of the cover
            {
                const float Rw = jlimit(34.0f, 80.0f, jmin(h, w) * 0.13f);   // TW243c: about the cover's proportion
                Path disc;   // a white middle with a gently wavy edge
                for (int s2 = 0; s2 <= 120; ++s2) {
                    const float a = s2 / 120.0f * MathConstants<float>::twoPi;
                    const float rr = Rw * (1.0f + 0.03f * std::sin(7.0f * a + 1.3f) + 0.015f * std::sin(13.0f * a));
                    const Point<float> p(c.x + std::cos(a) * rr, c.y + std::sin(a) * rr);
                    if (s2 == 0) disc.startNewSubPath(p); else disc.lineTo(p);
                }
                disc.closeSubPath();
                g.setColour(Colour(0xfffbf4ea));
                g.fillPath(disc);
                static const Image face = ImageCache::getFromMemory(BinaryData::stevie1975_jpg, BinaryData::stevie1975_jpgSize);
                if (face.isValid()) {
                    const float fh = Rw * 1.5f, fw = fh * face.getWidth() / (float) face.getHeight();
                    const juce::Rectangle<float> fr = juce::Rectangle<float>(c.x - fw * 0.5f, c.y - fh * 0.52f, fw, fh).toNearestInt().toFloat();
                    Graphics::ScopedSaveState keep(g);
                    g.reduceClipRegion(disc);
                    g.setImageResamplingQuality(Graphics::highResamplingQuality);
                    g.setOpacity(0.13f);  // TW245: barely there (TW243c had 0.3), so it melts into the white like the cover's sketch
                    // mirrored, so he looks the other way
                    g.drawImageTransformed(face, AffineTransform::scale(-fw / face.getWidth(), fh / face.getHeight()).translated(fr.getRight(), fr.getY()));
                    g.setOpacity(1.0f);
                    // fade to white toward the oval's edge
                    ColourGradient fade(Colour(0xfffbf4ea).withAlpha(0.0f), fr.getCentreX(), fr.getCentreY() - fh * 0.04f,
                                        Colour(0xfffbf4ea), fr.getCentreX() + fw * 0.5f, fr.getCentreY(), true);
                    fade.addColour(0.45, Colour(0xfffbf4ea).withAlpha(0.0f));
                    g.setGradientFill(fade);
                    g.fillRect(fr.expanded(2.0f));   // (a little past the photo, so its edges don't show)
                }
            }
        }
        else if (id == "u2") {
            // TW240: like The Unforgettable Fire cover - maroon bands with thin gold lines at the top and bottom, and
            // between them a sepia sky of wind-swept streaks over ruined, ivy-covered towers (drawn, faint)
            const Colour maroon(0xff8a1839), gold(0xffa2804c), cream(0xffeae4d9), dark(0xff1c1a15);
            const float topH = jlimit(18.0f, 70.0f, h * 0.09f), botH = jlimit(12.0f, 44.0f, h * 0.06f);
            const auto sky = r.withTrimmedTop(topH).withTrimmedBottom(botH);
            // the sky: light near the horizon, darker up top, with long streaks fanning out from the upper right
            g.setGradientFill(ColourGradient(Colour(0xff4a443b).withAlpha(0.55f), sky.getX(), sky.getY(),
                                             Colour(0xff9a9284).withAlpha(0.35f), sky.getX(), sky.getBottom(), false));
            g.fillRect(sky);
            const Point<float> fan(sky.getRight() - w * 0.18f, sky.getY() - h * 0.25f);
            for (int i = 0; i < 70; ++i) {
                const float a = MathConstants<float>::pi * (0.52f + rnd.nextFloat() * 0.5f);   // down and to the left
                const float len = jmax(w, h) * (0.5f + rnd.nextFloat() * 0.9f);
                const float start = len * rnd.nextFloat() * 0.3f;
                Path s;
                const Point<float> p0(fan.x + std::cos(a) * start, fan.y + std::sin(a) * start);
                const Point<float> p1(fan.x + std::cos(a) * len, fan.y + std::sin(a) * len);
                s.startNewSubPath(p0);
                s.quadraticTo((p0.x + p1.x) * 0.5f + (rnd.nextFloat() - 0.5f) * 160.0f, (p0.y + p1.y) * 0.5f + (rnd.nextFloat() - 0.5f) * 80.0f, p1.x, p1.y);
                g.setColour((rnd.nextFloat() < 0.6f ? cream : dark).withAlpha(0.02f + rnd.nextFloat() * 0.04f));
                g.strokePath(s, PathStrokeType(2.0f + rnd.nextFloat() * 9.0f, PathStrokeType::curved, PathStrokeType::rounded));
            }
            // the ground, and the ruin on it (right of centre)
            const float groundY = sky.getBottom() - jmax(10.0f, sky.getHeight() * 0.07f);
            g.setColour(Colour(0xffb8ae9c).withAlpha(0.16f));
            g.fillRect(sky.getX(), groundY, sky.getWidth(), sky.getBottom() - groundY);
            const float bw = jmin(sky.getWidth() * 0.62f, 760.0f), bh = jmin(bw * 0.5f, sky.getHeight() * 0.62f);
            const float bx = sky.getRight() - bw - jmin(w * 0.06f, 60.0f);
            Path ruin, arches;
            auto tower = [&] (float x0, float tw, float th) {   // a round tower: a column with a rounded top
                ruin.addRoundedRectangle(bx + x0 * bw, groundY - th * bh, tw * bw, th * bh + 1.0f, tw * bw * 0.45f, tw * bw * 0.25f, true, true, false, false);
            };
            auto block = [&] (float x0, float x1, float top) {   // a broken wall: its top edge ragged
                Path b;
                b.startNewSubPath(bx + x0 * bw, groundY + 1.0f);
                for (float x = x0; x < x1; x += 0.012f)
                    b.lineTo(bx + x * bw, groundY - (top - rnd.nextFloat() * 0.06f) * bh);
                b.lineTo(bx + x1 * bw, groundY - (top - rnd.nextFloat() * 0.06f) * bh);
                b.lineTo(bx + x1 * bw, groundY + 1.0f);
                b.closeSubPath();
                ruin.addPath(b);
            };
            block(0.0f, 0.17f, 0.36f);    // a low wall, far left
            block(0.19f, 0.67f, 0.74f);   // the main block
            block(0.67f, 0.74f, 0.42f);
            block(0.74f, 0.92f, 0.6f);    // the right wing
            tower(0.20f, 0.05f, 0.9f);
            tower(0.33f, 0.06f, 1.0f);
            tower(0.555f, 0.075f, 0.98f);
            tower(0.86f, 0.05f, 0.8f);
            // ivy bulging over the edges: soft round clumps all along the outline
            {
                Path outline(ruin);
                const float len = outline.getLength();
                for (float d = 0; d < len; d += 6.0f + rnd.nextFloat() * 6.0f) {
                    const auto pt = outline.getPointAlongPath(d);
                    if (pt.y > groundY - 3.0f) continue;
                    const float rr = 2.5f + rnd.nextFloat() * jmax(3.0f, bw * 0.012f);
                    ruin.addEllipse(pt.x - rr, pt.y - rr, rr * 2.0f, rr * 2.0f);
                }
                // a bush on the far left
                ruin.addEllipse(bx - 0.03f * bw, groundY - 0.32f * bh, 0.12f * bw, 0.34f * bh);
            }
            auto arch = [&] (float x0, float aw, float ah) {
                Path a;
                a.addRoundedRectangle(bx + x0 * bw, groundY - ah * bh, aw * bw, ah * bh, aw * bw * 0.5f, aw * bw * 0.5f, true, true, false, false);
                arches.addPath(a);
            };
            arch(0.27f, 0.045f, 0.36f);
            arch(0.46f, 0.06f, 0.30f);
            arch(0.31f, 0.03f, 0.18f);
            arch(0.78f, 0.035f, 0.22f);
            g.setColour(dark.withAlpha(0.5f));
            g.fillPath(ruin);
            g.setColour(Colour(0xffd8d0c0).withAlpha(0.32f));   // daylight through the arches
            g.fillPath(arches);
            // ivy: pale leaves all over it (the photo's foliage glows almost white)
            const auto rb = ruin.getBounds();
            const int clumps = (int) jlimit(60.0f, 600.0f, rb.getWidth() * rb.getHeight() / 500.0f);
            for (int i = 0; i < clumps; ++i) {   // leaves grow in clumps, lit from the upper left
                const float cx = rb.getX() + rnd.nextFloat() * rb.getWidth(), cy = rb.getY() + rnd.nextFloat() * rb.getHeight();
                const float spread = 4.0f + rnd.nextFloat() * jmax(6.0f, bw * 0.02f);
                const float lit = 0.04f + rnd.nextFloat() * 0.12f;
                for (int j = 0; j < 12; ++j) {
                    const float x = cx + (rnd.nextFloat() - 0.5f) * spread * 2.0f, y = cy + (rnd.nextFloat() - 0.5f) * spread * 2.0f;
                    if (!ruin.contains(x, y) || arches.contains(x, y)) continue;
                    const float sz = 1.2f + rnd.nextFloat() * 2.6f;
                    g.setColour(cream.withAlpha(lit + rnd.nextFloat() * 0.06f));
                    g.fillEllipse(x - sz * 0.5f, y - sz * 0.5f, sz, sz * 0.8f);
                }
            }
            // the bands and their gold lines
            g.setColour(maroon.withAlpha(0.85f));
            g.fillRect(r.withHeight(topH));
            g.fillRect(r.withTop(r.getBottom() - botH));
            g.setColour(gold.withAlpha(0.8f));
            g.fillRect(r.getX(), r.getY() + topH - 1.5f, w, 1.5f);
            g.fillRect(r.getX(), r.getBottom() - botH, w, 1.5f);
        }
        else if (id == "jazzlabel") {
            // TW257: kept simple - just black and greys, with a 1950s jazz-label badge in the bottom right corner:
            // a blue oval at the lower left, a blue rectangle at the upper right, "JAZZ NOTES" (TW287) in bold capitals under
            // the rectangle (200 x 65 units; the letters a brighter blue so they show on black)
            const float bw = jlimit(140.0f, 240.0f, w * 0.2f), k = bw / 200.0f, m = jmax(12.0f, bw * 0.07f);
            const float ox = r.getRight() - bw - m, oy = r.getBottom() - 65.0f * k - m;
            const Colour blue(0xff0044aa);
            g.setColour(blue);
            g.fillRect(r.getX(), r.getY(), jlimit(10.0f, 28.0f, w * 0.02f), h);   // a tall blue bar down the left side
            g.fillRect(ox + 76.85f * k, oy, 117.03f * k, 33.58f * k);
            g.fillEllipse(ox, oy + 22.26f * k, 74.5f * k, 42.74f * k);
            GlyphArrangement ga;
            {   // heavy capitals (the Mac's Helvetica Neue Bold; plain bold if it's missing)
                Font f("Helvetica Neue", "Bold", 40.0f);
                if (f.getTypefaceStyle() != "Bold") f = Font(40.0f, Font::bold);
                ga.addLineOfText(f, "JAZZ NOTES", 0.0f, 0.0f);   // TW287: was "JAZZ LABEL"
            }
            Path p; ga.createPath(p);
            const auto b = p.getBounds();
            if (!b.isEmpty()) {
                const juce::Rectangle<float> slot(ox + 79.0f * k, oy + 39.3f * k, 114.9f * k, 12.4f * k);
                p.applyTransform(AffineTransform::translation(-b.getX(), -b.getY()).scaled(slot.getWidth() / b.getWidth(), slot.getHeight() / b.getHeight()).translated(slot.getX(), slot.getY()));
                g.setColour(Colour(0xff2f6fd6));
                g.fillPath(p);
            }
        }
        else if (id == "ledzeppelin") {
            // TW256: the first Led Zeppelin album cover (George Hardie's drawing of the airship on fire - public
            // domain, see Source/art/ledzeppelin-SOURCE.txt) on the right, faint: the black ink is a dark shadow and
            // the cream paper a slight light, so it sits in the theme's own dark colours. The "LED ZEPPELIN"
            // lettering and the Atlantic logo are left out, and its left edge fades away.
            struct Layers { Image shade, light; };
            static const Layers layers = [] {
                Layers l;
                const Image src = ImageCache::getFromMemory(BinaryData::ledzeppelin_jpg, BinaryData::ledzeppelin_jpgSize);
                const int iw = src.getWidth(), ih = src.getHeight();
                l.shade = Image(Image::ARGB, iw, ih, true);
                l.light = Image(Image::ARGB, iw, ih, true);
                const Image::BitmapData in(src, Image::BitmapData::readOnly);
                Image::BitmapData sh(l.shade, Image::BitmapData::writeOnly), li(l.light, Image::BitmapData::writeOnly);
                for (int y = 0; y < ih; ++y)
                    for (int x = 0; x < iw; ++x) {
                        const float fx = (float) x / iw, fy = (float) y / ih;
                        float m = jlimit(0.0f, 1.0f, fx / 0.5f) * jlimit(0.0f, 1.0f, fy / 0.06f);   // the left (and top) edge fades away
                        m = m * m * (3.0f - 2.0f * m);
                        float lum = in.getPixelColour(x, y).getBrightness();
                        if (fx < 0.35f && fy < 0.08f) lum = 1.0f;                        // the lettering: paper
                        if (fx > 0.84f && fx < 0.98f && fy > 0.88f && fy < 0.98f) lum = 0.0f;   // the logo: like the tower around it
                        sh.setPixelColour(x, y, Colours::black.withAlpha(std::pow(1.0f - lum, 1.2f) * m));
                        li.setPixelColour(x, y, Colour(0xffefe9dc).withAlpha(lum * m));
                    }
                return l;
            }();
            const float side = jmin(h, w * 0.75f);
            const juce::Rectangle<float> dest(r.getRight() - side, r.getBottom() - side, side, side);
            g.setImageResamplingQuality(Graphics::highResamplingQuality);
            g.setOpacity(0.12f);
            g.drawImage(layers.light, dest, RectanglePlacement::stretchToFit);
            g.setOpacity(0.6f);
            g.drawImage(layers.shade, dest, RectanglePlacement::stretchToFit);
            g.setOpacity(1.0f);
        }
    }

    // TW248: the background picture is drawn once and kept, then just copied on each redraw (the main area
    // redraws many times a second as the meters move, and some pictures - U2's ivy, Rush's stars - take a lot of
    // drawing). It's drawn again only when something it depends on changes: the theme, the area's size, the
    // screen's sharpness, your own background picture or its settings, or the Miles Davis shadow strength.
    struct ArtCache { Image image; String key; uint32 used = 0; };
    inline ArtCache * artCaches() { static ArtCache c[2]; return c; }   // two kept at once (e.g. Retina screen and a normal one) - TW249: was 3
    // TW249: a theme without a picture: let go of the kept pictures (about 10 MB each)
    inline void releaseArt()
    {
        for (int i = 0; i < 2; ++i) if (artCaches()[i].image.isValid()) { artCaches()[i] = ArtCache(); std::cout << "ARTCACHE released" << std::endl; }
    }
    inline void drawArt (Graphics & g, juce::Rectangle<float> r)
    {
        if (!hasArt() || r.isEmpty()) return;
        // test copies: TW_ART_NOCACHE=1 draws it every time as before; TW_ART_TIMING=1 prints how long redraws take
        static const bool noCache = SystemStats::getEnvironmentVariable("TW_ART_NOCACHE", {}).isNotEmpty();
        static const bool timing = SystemStats::getEnvironmentVariable("TW_ART_TIMING", {}).isNotEmpty();
        static double sumMs = 0.0, lastPrint = 0.0; static int calls = 0;
        const double t0 = timing ? Time::getMillisecondCounterHiRes() : 0.0;
        if (timing) {   // test copies: once per theme, time 20 redraws done the old way and 20 the new way (off-screen)
            static String benched;
            if (benched != current().id) {
                benched = current().id;
                const int iw = roundToInt(r.getWidth() * 2.0f), ih = roundToInt(r.getHeight() * 2.0f);
                Image dst(Image::ARGB, iw, ih, true);
                Graphics dg(dst);
                dg.addTransform(AffineTransform::translation(-r.getX(), -r.getY()).scaled(2.0f));
                double ta = Time::getMillisecondCounterHiRes();
                for (int i = 0; i < 20; ++i) drawArtUncached(dg, r);
                double tb = Time::getMillisecondCounterHiRes();
                Image kept(Image::ARGB, iw, ih, true);
                { Graphics kg(kept); kg.addTransform(AffineTransform::translation(-r.getX(), -r.getY()).scaled(2.0f)); drawArtUncached(kg, r); }
                double tc = Time::getMillisecondCounterHiRes();
                for (int i = 0; i < 20; ++i) dg.drawImageTransformed(kept, AffineTransform::scale(0.5f).translated(r.getX(), r.getY()));
                double td = Time::getMillisecondCounterHiRes();
                std::cout << "ARTBENCH " << current().id << " " << iw << "x" << ih << ": old way " << String((tb - ta) / 20.0, 2)
                          << " ms per redraw, new way " << String((td - tc) / 20.0, 2) << " ms per redraw" << std::endl;
            }
        }

        if (noCache) drawArtUncached(g, r);
        else {
            const float scale = jlimit(1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
            const int pw = jmax(1, roundToInt(r.getWidth() * scale)), ph = jmax(1, roundToInt(r.getHeight() * scale));
            const auto & up = userPicture();
            String key;
            key << current().id << "|" << pw << "x" << ph << "|" << scale << "|" << milesShadow()
                << "|" << up.path << "|" << up.opacity << "|" << up.size << "|" << up.blur << "|" << (up.image.isValid() ? 1 : 0);
            ArtCache * all = artCaches();
            ArtCache * found = nullptr;
            for (int i = 0; i < 2 && found == nullptr; ++i) if (all[i].key == key && all[i].image.isValid()) found = all + i;
            if (found == nullptr) {   // not kept yet: replace the one used longest ago
                found = all;
                for (int i = 1; i < 2; ++i) if (all[i].used < found->used) found = all + i;
                found->key = {};
            }
            auto & c = *found;
            c.used = Time::getMillisecondCounter();
            if (key != c.key || !c.image.isValid()) {
                const double d0 = Time::getMillisecondCounterHiRes();
                c.image = Image(Image::ARGB, pw, ph, true);
                Graphics ig(c.image);
                ig.addTransform(AffineTransform::translation(-r.getX(), -r.getY()).scaled(pw / r.getWidth(), ph / r.getHeight()));
                drawArtUncached(ig, r);
                c.key = key;
                if (timing) std::cout << "ARTCACHE drew " << current().id << " " << pw << "x" << ph << " in " << String(Time::getMillisecondCounterHiRes() - d0, 1) << " ms" << std::endl;
            }
            Graphics::ScopedSaveState save(g);
            g.reduceClipRegion(r.toNearestInt());
            g.drawImageTransformed(c.image, AffineTransform::scale(r.getWidth() / pw, r.getHeight() / ph).translated(r.getX(), r.getY()));
        }

        if (timing) {
            const double now = Time::getMillisecondCounterHiRes();
            sumMs += now - t0; ++calls;
            if (now - lastPrint > 3000.0) {
                std::cout << "ARTTIME " << current().id << (noCache ? " (every time)" : " (kept)") << ": " << calls
                          << " redraws, average " << String(sumMs / jmax(1, calls), 3) << " ms" << std::endl;
                sumMs = 0.0; calls = 0; lastPrint = now;
            }
        }
    }

    // the title colour (Classic: SonobusTW green)
    inline Colour title() { return Colour(current().title); }
    // TW205: the Rush theme's own fonts (2112 cover lettering): Zilla Slab for text, Ultra for the title.
    // TW209: the text font follows the theme straight away too (JUCE's fonts now look their typeface up again
    // after the cache is cleared, so letters don't get mixed up on a Mac).
    // TW212: the Miles Davis theme has its own too (Pathway Gothic, tall and narrow like the Kind of Blue cover)
    inline int & rushFontsState() { static int s = -1; return s; }   // -1 = not decided yet, 0 normal, 1 Rush, 2 Miles Davis
    inline bool rushFonts() { return rushFontsState() == 1; }
    inline bool milesFonts() { return rushFontsState() == 2; }
    inline bool themeFonts() { return rushFontsState() > 0; }
    inline bool rushTitle() { return String(current().id) == "rush"; }
    inline bool milesTitle() { return String(current().id) == "milesdavis"; }
    inline bool u2Title() { return String(current().id) == "u2"; }
    inline bool stevieTitle() { return String(current().id) == "stevie"; }   // TW243
    inline bool beatlesTitle() { return String(current().id) == "beatles"; }   // TW244
    inline bool metallicaTitle() { return String(current().id) == "metallica"; }
    inline bool jazzlabelTitle() { return String(current().id) == "jazzlabel"; }   // TW257: tall bold capitals
    inline bool ledzepTitle() { return String(current().id) == "ledzeppelin"; }   // TW256: bold orange capitals   // TW241: grey metal letters, tilted up
    // TW241: the letters filled with brushed grey metal (light at the top and bottom, darker in the middle), with a
    // dark shadow below and a faint light edge above, like the "Black Album" cover's logo
    struct MetalLetters : public ImageEffectFilter {
        void applyEffect (Image & image, Graphics & g, float scaleFactor, float alpha) override {
            const int d = jmax(1, roundToInt(scaleFactor));
            g.addTransform(AffineTransform::rotation(-0.07f, image.getWidth() * 0.5f, image.getHeight() * 0.5f));   // tilted a little upward
            g.setColour(Colours::black.withMultipliedAlpha(alpha));
            g.drawImageAt(image, d, d * 2, true);
            g.setColour(Colours::white.withAlpha(0.18f * alpha));
            g.drawImageAt(image, 0, -d, true);
            const float ih = (float) image.getHeight();
            ColourGradient metal(Colour(0xffe0e0e0), 0, ih * 0.25f, Colour(0xffb0b0b0), 0, ih * 0.78f, false);
            metal.addColour(0.45, Colour(0xff9a9a9a));
            metal.addColour(0.52, Colour(0xff3a3a3a));
            metal.addColour(0.7, Colour(0xff707070));
            metal.multiplyOpacity(alpha);
            g.setGradientFill(metal);
            g.drawImageAt(image, 0, 0, true);
        }
    };
    inline ImageEffectFilter * metalLetters() { static MetalLetters m; return &m; }   // TW240: the title in a brush script, like the cover's gold lettering
    // call after the theme is set: switches the text font to Zilla Slab (Rush) or back. True if it changed.
    inline bool syncRushFonts()
    {
        const int want = rushTitle() ? 1 : milesTitle() ? 2 : 0;
        if (rushFontsState() == want) return false;
        static const String normalFallback = Font::getFallbackFontName();   // kept from before Rush ever ran
        const bool first = rushFontsState() < 0;
        rushFontsState() = want;
        if (!want) Font::setFallbackFontName (normalFallback);
        if (want || !first) Typeface::clearTypefaceCache();
        std::cout << "THEME text font now: " << (want == 1 ? "Zilla Slab (Rush)" : want == 2 ? "Pathway Gothic (Miles Davis)" : "normal") << std::endl;
        return !first;
    }

    // fills the window background
    inline void fillBackground (Graphics & g, juce::Rectangle<int> area, Colour classicColour)
    {
        if (isClassic()) { g.setColour(classicColour); g.fillRect(area); return; }
        const auto & t = current();
        g.setGradientFill(ColourGradient(Colour(t.bgTop), (float) area.getX(), (float) area.getY(),
                                         Colour(t.bgBottom), (float) area.getRight(), (float) area.getBottom(), false));
        g.fillRect(area);
    }

    // TW239: the Rush theme's cover lettering: headings turquoise with a pale-pink edge (like the SonobusTW title),
    // the "2112" blue made brighter to read on black, and the pink for names
    inline Colour rushHeading() { return Colour(0xff13b4d4); }   // the "RUSH" turquoise (like the SonobusTW title)
    inline Colour rushBrightBlue() { return Colour(0xff6a84e6); }
    inline Colour rushPink() { return Colour(0xffdcc6d3); }
    struct RushOutline : public ImageEffectFilter {
        void applyEffect (Image & image, Graphics & g, float scaleFactor, float alpha) override {
            const int d = jmax(1, roundToInt(scaleFactor));   // about 1 point
            g.setColour(rushPink().withMultipliedAlpha(alpha));
            for (int dx = -d; dx <= d; dx += d)
                for (int dy = -d; dy <= d; dy += d)
                    if (dx != 0 || dy != 0) g.drawImageAt(image, dx, dy, true);
            g.setOpacity(alpha);
            g.drawImageAt(image, 0, 0, false);
        }
    };
    inline ImageEffectFilter * rushOutline() { static RushOutline o; return &o; }
    // a heading: "2112" blue with the pink edge in the Rush theme, otherwise its normal colour
    inline void styleHeading (Label & l, Colour normal)
    {
        l.setColour(Label::textColourId, rushTitle() ? rushHeading() : normal);
        l.setComponentEffect(rushTitle() ? rushOutline() : nullptr);
    }
}
