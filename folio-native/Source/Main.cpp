/* Folio Native: the folio's own page in a window, and the rack in the same
   process. The page is exactly the one the local server serves; the only
   thing it learns here is that window.__JUCE__ exists, and js/audio.js sends
   its notes to the rack through it instead of down a MIDI cable. */
#include "Rack.h"
#include <cstdlib>

using namespace juce;

#if JUCE_WINDOWS
 extern "C" __declspec(dllimport) long __stdcall DwmSetWindowAttribute (void*, unsigned long, const void*, unsigned long);
 #pragma comment (lib, "dwmapi.lib")
#endif

/* The page's own colours (folio.css --ground, --ink): the window's header wears them too (the user 04/12: "folio
   really shouldn't open as generic icon and have the ugly header"). */
static const Colour ground (0xffeae0cc), ink (0xff3b2f1e);

/* Windows 11 draws the title bar in the page's paper and ink (older Windows ignores it and keeps its own). */
static void paperCaption (Component& window)
{
   #if JUCE_WINDOWS
    if (auto* peer = window.getPeer())
    {
        const auto ref = [] (Colour c) { return (unsigned long) c.getRed() | ((unsigned long) c.getGreen() << 8) | ((unsigned long) c.getBlue() << 16); };
        const unsigned long caption = ref (ground), text = ref (ink), border = ref (ground.darker (0.15f));
        DwmSetWindowAttribute (peer->getNativeHandle(), 35 /* DWMWA_CAPTION_COLOR */, &caption, sizeof caption);
        DwmSetWindowAttribute (peer->getNativeHandle(), 36 /* DWMWA_TEXT_COLOR */, &text, sizeof text);
        DwmSetWindowAttribute (peer->getNativeHandle(), 34 /* DWMWA_BORDER_COLOR */, &border, sizeof border);
    }
   #else
    ignoreUnused (window);
   #endif
}

/* The Rack menu as part of the page: paper, a hairline under it, its name in letterspaced small caps. */
struct PaperLook : public LookAndFeel_V4
{
    PaperLook()
    {
        setColour (PopupMenu::backgroundColourId, ground.brighter (0.03f));
        setColour (PopupMenu::textColourId, ink);
        setColour (PopupMenu::headerTextColourId, ink);
        setColour (PopupMenu::highlightedBackgroundColourId, ground.darker (0.08f));
        setColour (PopupMenu::highlightedTextColourId, ink);
        setColour (ResizableWindow::backgroundColourId, ground);
    }
    Font serif (float h) const { return Font (FontOptions ("Palatino Linotype", h, Font::plain)); }
    Font getMenuBarFont (MenuBarComponent&, int, const String&) override { return serif (14.0f); }
    Font getPopupMenuFont() override { return serif (15.0f); }
    int getMenuBarItemWidth (MenuBarComponent&, int, const String& text) override
    {
        return GlyphArrangement::getStringWidthInt (serif (12.0f).withExtraKerningFactor (0.18f), text.toUpperCase()) + 28;
    }
    void drawMenuBarBackground (Graphics& g, int w, int h, bool, MenuBarComponent&) override
    {
        g.fillAll (ground);
        g.setColour (ink.withAlpha (0.12f));
        g.fillRect (0, h - 1, w, 1);
    }
    void drawMenuBarItem (Graphics& g, int w, int h, int, const String& text, bool over, bool open, bool, MenuBarComponent&) override
    {
        g.setColour (ink.withAlpha (open || over ? 0.9f : 0.5f));
        g.setFont (serif (12.0f).withExtraKerningFactor (0.18f));
        g.drawFittedText (text.toUpperCase(), 0, 0, w, h, Justification::centred, 1);
    }
};

static File appData()
{
    return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Folio Native");
}

//==============================================================================
class PluginWindow : public DocumentWindow
{
public:
    PluginWindow (AudioPluginInstance& p, const String& title, std::function<void()> onClose)
        : DocumentWindow (title, Colours::darkgrey, DocumentWindow::closeButton), closed (std::move (onClose))
    {
        setUsingNativeTitleBar (true);
        if (auto* editor = p.createEditorIfNeeded())
            setContentOwned (editor, true);
        setResizable (false, false);
        centreWithSize (jmax (300, getWidth()), jmax (200, getHeight()));
        setVisible (true);
    }
    void closeButtonPressed() override { closed(); }

private:
    std::function<void()> closed;
};

//==============================================================================
class FolioView : public WebBrowserComponent, private Timer
{
public:
    FolioView (Rack& r, const String& startUrl)
        : WebBrowserComponent (options (r)), url (startUrl)
    {
        open();
    }

    /* The one button: if the folio's own server is not answering, this
       window brings it up the way the Hub and the agents do (pm2's folio-dev,
       which outlives the window), then loads the page once it answers. A
       URL given on the command line is loaded as it is. */
    void open()
    {
        stopTimer();
        if (! isLocalFolio() || serverAnswers())
            return goToURL (url);

        notice ("Opening the folio…", "Starting its server.");
        Thread::launch ([root = File (FOLIO_NATIVE_DIR).getParentDirectory()]
        {
            ChildProcess pm2;
            if (pm2.start ("cmd /c pm2 start \"" + root.getChildFile ("ecosystem.config.cjs").getFullPathName() + "\"", 0))
                pm2.waitForProcessToFinish (30000);
        });
        waitedMs = 0;
        startTimer (300);
    }

    /* A first load can race the server pm2 is still starting (the Court's
       DAW widget opens the window cold): try again a few times, a second
       apart, before saying so. */
    bool pageLoadHadNetworkError (const String& error) override
    {
        if (isLocalFolio() && retries < 10)
        {
            ++retries;
            Timer::callAfterDelay (1000, [safe = Component::SafePointer<FolioView> (this)] { if (safe != nullptr) safe->open(); });
            return false;
        }
        notice ("The folio server is not answering.",
                "Choose Rack &rarr; Reload page to start it again. Your music is safe.", error);
        return false;
    }
    void pageFinishedLoading (const String& u) override
    {
        if (u.startsWith ("http")) retries = 0;
        if (auto f = std::exchange (onFirstPage, nullptr)) f();
    }

    /* Called once, when the first page (the folio, or a notice) has drawn: the window fades in then. */
    std::function<void()> onFirstPage;

    void newWindowAttemptingToLoad (const String& newUrl) override { URL (newUrl).launchInDefaultBrowser(); }

    void reload() { retries = 0; open(); }
    void navigate (const String& newUrl) { url = newUrl; open(); }

private:
    void timerCallback() override
    {
        waitedMs += 300;
        if (serverAnswers())
        {
            stopTimer();
            goToURL (url);
        }
        else if (waitedMs > 20000)
        {
            stopTimer();
            notice ("The folio server would not start.",
                    "pm2 did not bring up folio-dev. Run <code>node server.mjs</code> in the folio, "
                    "then choose Rack &rarr; Reload page. Your music is safe.");
        }
    }

    bool isLocalFolio() const { return url.startsWith ("http://localhost:4173"); }

    static bool serverAnswers()
    {
        StreamingSocket socket;
        return socket.connect ("127.0.0.1", 4173, 250);
    }

    void notice (const String& title, const String& body, const String& detail = {})
    {
        const String html =
            "<!doctype html><meta charset=utf-8><body style=\"background:#efe6d2;color:#3b3226;"
            "font:18px Georgia,serif;display:flex;align-items:center;justify-content:center;height:90vh\">"
            "<div style=\"max-width:32em\"><p><b>" + title + "</b></p><p>" + body + "</p>"
            + (detail.isNotEmpty() ? "<p style=\"opacity:.6;font-size:14px\">" + detail + "</p>" : String())
            + "</div>";
        /* a file, not a data: URL: WebView2 leaves a data: page blank (black), and the window looked hung */
        const auto page = appData().getChildFile ("notice.html");
        appData().createDirectory();
        page.replaceWithText (html);
        goToURL (URL (page).toString (false));
    }

    int waitedMs = 0;
    int retries = 0;
    static Options options (Rack& rack)
    {
        return Options{}
            .withBackend (Options::Backend::webview2)
            .withWinWebView2Options (Options::WinWebView2{}
                                         .withUserDataFolder (appData().getChildFile ("WebView2"))
                                         .withStatusBarDisabled()
                                         .withBackgroundColour (Colour (0xffeae0cc)))
            .withNativeIntegrationEnabled()
            .withEventListener ("folioMidi", [&rack] (var message)
            {
                if (auto* events = message["events"].getArray())
                    rack.enqueue (*events, (double) message["now"]);
            })
            .withNativeFunction ("folioRack", [&rack] (const Array<var>&, NativeFunctionCompletion done)
            {
                done (rack.status());
            });
    }

    String url;
};

//==============================================================================
class MainWindow : public DocumentWindow, private MenuBarModel, private Timer
{
public:
    MainWindow (Rack& r, const String& url)
        : DocumentWindow ("Folio", Colour (0xffeae0cc), DocumentWindow::allButtons), rack (r)
    {
        setUsingNativeTitleBar (true);
        setLookAndFeel (&look);
        setMenuBar (this, 26);
        view = new FolioView (rack, url);
        setContentOwned (view, false);
        setResizable (true, false);
        if (! restoreWindowStateFromString (appData().getChildFile ("window.txt").loadFileAsString()))
            centreWithSize (1400, 900);
        /* The opening (the user 03/12, from the Court's DAW widget: "the folio window has a nice transition"):
           the window stays clear until its first page has drawn, then fades in over a breath, never a black
           frame. A page that never answers still shows the window after a few seconds. */
        setAlpha (0.0f);
        setVisible (true);
        paperCaption (*this);
        view->onFirstPage = [this] { fadeIn(); };
        Timer::callAfterDelay (6000, [safe = Component::SafePointer<MainWindow> (this)] { if (safe != nullptr) safe->fadeIn(); });
    }

    void fadeIn()
    {
        if (fadeStart != 0) return;
        fadeStart = Time::getMillisecondCounter();
        startTimerHz (60);
    }

    void timerCallback() override
    {
        const auto t = jlimit (0.0, 1.0, (Time::getMillisecondCounter() - fadeStart) / 420.0);
        const auto eased = 1.0 - std::pow (1.0 - t, 3.0);            /* ease-out */
        setAlpha ((float) eased);
        if (t >= 1.0) { stopTimer(); setAlpha (1.0f); toFront (true); }
    }

    ~MainWindow() override
    {
        appData().createDirectory();
        appData().getChildFile ("window.txt").replaceWithText (getWindowStateAsString());
        editors.clear();
        setMenuBar (nullptr);
        setLookAndFeel (nullptr);
    }

    void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }

    void navigate (const String& url) { view->navigate (url); }

private:
    enum { audioSettings = 1, reloadPage, saveStates, instrumentBase = 100 };

    StringArray getMenuBarNames() override { return { "Rack" }; }

    PopupMenu getMenuForIndex (int, const String&) override
    {
        PopupMenu m;
        m.addItem (audioSettings, "Audio settings...");
        m.addItem (reloadPage, "Reload page");
        m.addSeparator();
        int k = 0;
        for (auto& i : rack.instruments())
            m.addItem (instrumentBase + k++,
                       String ("Open ") + i->name + " (MIDI " + String (i->channel + 1) + ")");
        if (rack.instruments().empty())
            m.addItem (-1, rack.isReady() ? "No instruments" : "Instruments loading...", false);
        m.addSeparator();
        m.addItem (saveStates, "Save instrument states", rack.isReady());
        return m;
    }

    void menuItemSelected (int id, int) override
    {
        if (id == audioSettings)
        {
            auto* selector = new AudioDeviceSelectorComponent (rack.devices(), 0, 0, 2, 2, false, false, true, false);
            selector->setSize (500, 400);
            DialogWindow::LaunchOptions o;
            o.content.setOwned (selector);
            o.dialogTitle = "Audio settings";
            o.useNativeTitleBar = true;
            o.resizable = false;
            o.launchAsync();
        }
        else if (id == reloadPage)
        {
            view->reload();
        }
        else if (id == saveStates)
        {
            auto result = rack.saveStates();
            AlertWindow::showMessageBoxAsync (result.wasOk() ? MessageBoxIconType::InfoIcon : MessageBoxIconType::WarningIcon,
                                              "Instrument states",
                                              result.wasOk() ? "Saved beside rack.json." : result.getErrorMessage());
        }
        else if (id >= instrumentBase)
        {
            const auto index = (size_t) (id - instrumentBase);
            if (index >= rack.instruments().size()) return;
            auto& inst = *rack.instruments()[index];
            auto* key = inst.plugin.get();
            if (editors.count (key)) { editors[key]->toFront (true); return; }
            editors[key] = std::make_unique<PluginWindow> (*inst.plugin, inst.name + " (MIDI " + String (inst.channel + 1) + ")",
                [this, key] { MessageManager::callAsync ([this, key] { editors.erase (key); }); });
        }
    }

    PaperLook look;
    Rack& rack;
    FolioView* view = nullptr;
    uint32 fadeStart = 0;
    std::map<AudioPluginInstance*, std::unique_ptr<PluginWindow>> editors;
};

//==============================================================================
class FolioApplication : public JUCEApplication
{
public:
    const String getApplicationName() override    { return "Folio"; }
    const String getApplicationVersion() override { return "0.1.0"; }
    bool moreThanOneInstanceAllowed() override    { return false; }

    void initialise (const String& commandLine) override
    {
        /* Folio's scheduler runs on the page's AudioContext clock even though
           the rack makes the sound, and a pad-only session never makes the
           gesture Chrome's autoplay policy waits for. */
        String args ("--autoplay-policy=no-user-gesture-required");
        /* the page is always open to a CDP client on this machine, so an agent
           can see what the player sees; FOLIO_NATIVE_DEVTOOLS moves the port */
        const auto port = SystemStats::getEnvironmentVariable ("FOLIO_NATIVE_DEVTOOLS", "9334");
        args << " --remote-debugging-port=" << port;
        _putenv_s ("WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS", args.toRawUTF8());

        auto url = commandLine.unquoted().trim();
        if (! url.startsWithIgnoreCase ("http"))
            url = "http://localhost:4173/";

        rack = std::make_unique<Rack>();
        window = std::make_unique<MainWindow> (*rack, url);
        rack->start();
    }

    void shutdown() override
    {
        window = nullptr;
        rack = nullptr;
    }

    void systemRequestedQuit() override { quit(); }

    /* folio.cmd with a URL while the window is open: go there, in this
       window, rather than open a second one */
    void anotherInstanceStarted (const String& commandLine) override
    {
        if (window == nullptr) return;
        const auto url = commandLine.unquoted().trim();
        if (url.startsWithIgnoreCase ("http"))
            window->navigate (url);
        /* the Court's DAW widget clicked while Folio is open: bring it back, minimised or not */
        if (window->isMinimised()) window->setMinimised (false);
        window->toFront (true);
    }

private:
    std::unique_ptr<Rack> rack;
    std::unique_ptr<MainWindow> window;
};

START_JUCE_APPLICATION (FolioApplication)
