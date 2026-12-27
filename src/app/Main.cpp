#include "MainComponent.h"

class GuitarRackApplication final : public juce::JUCEApplication
{
public:
    GuitarRackApplication() { Updater::waitForPreviousVersion (getCommandLineParameterArray()); }

    const juce::String getApplicationName() override    { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void initialise (const juce::String&) override
    {
        juce::PropertiesFile::Options options;
        options.applicationName = getApplicationName();
        options.filenameSuffix = ".settings";
        options.folderName = getApplicationName();
        options.osxLibrarySubFolder = "Application Support";
        settings = std::make_unique<juce::PropertiesFile> (options);

        // Kept small, for working out soundcard problems after the fact.
        logger = std::make_unique<juce::FileLogger> (options.getDefaultFile().getSiblingFile ("Guitar Rack.log"),
                                                     "Guitar Rack " + getApplicationVersion() + ", " + juce::SystemStats::getOperatingSystemName(),
                                                     128 * 1024);
        juce::Logger::setCurrentLogger (logger.get());
        window = std::make_unique<MainWindow> (*settings);
    }

    void shutdown() override
    {
        window.reset();
        juce::Logger::setCurrentLogger (nullptr);
        logger.reset();
        settings.reset();
        if (newVersion != juce::File())
            Updater::startNewVersion (newVersion);
    }

    void systemRequestedQuit() override { quit(); }

private:
    class MainWindow final : public juce::DocumentWindow
    {
    public:
        explicit MainWindow (juce::PropertiesFile& settingsToUse)
            : DocumentWindow (JUCE_APPLICATION_NAME_STRING, juce::Colour (0xff161518), minimiseButton | maximiseButton | closeButton),
              settings (settingsToUse)
        {
            auto main = std::make_unique<MainComponent> (settings, std::make_unique<juce::AudioDeviceManager>());
            component = main.get();
            component->onFullScreen = [this] (bool on)
            {
                // Not straight away: this replaces the window that the click or key came from.
                juce::MessageManager::callAsync ([safe = SafePointer<MainWindow> (this), on]
                                                 { if (safe != nullptr) safe->setBorderless (on); });
            };
            component->onQuit = [] { getInstance()->systemRequestedQuit(); };
            component->onRestart = [] (const juce::File& updated)
            {
                static_cast<GuitarRackApplication*> (getInstance())->newVersion = updated;
                getInstance()->systemRequestedQuit();
            };

            setTitleBarHeight (0);
            setDropShadowEnabled (false);
            setUsingNativeTitleBar (true);
            setContentOwned (new ScaledView (std::move (main)), true);
            setResizable (true, false);
            setResizeLimits (800, 450, 16384, 16384);
            centreWithSize (1152, 648);
            if (const auto saved = settings.getValue ("window"); saved.isNotEmpty())
                restoreWindowStateFromString (saved);

            setBorderless (settings.getBoolValue ("fullScreen", true));
            setVisible (true);
            component->grabKeyboardFocus();

            component->updater.removePreviousVersion(); // this one works
            if (component->checksForUpdates())
                component->updater.check();
        }

        ~MainWindow() override
        {
            if (! borderless)
                settings.setValue ("window", getWindowStateAsString());
            settings.setValue ("fullScreen", borderless);
            if (borderless)
                juce::Desktop::getInstance().setKioskModeComponent (nullptr);
        }

        /** Full screen as an ordinary window without a frame, so switching to other programs is instant. */
        void setBorderless (bool on)
        {
            if (std::exchange (borderless, on) != on)
            {
                auto& desktop = juce::Desktop::getInstance();
                if (on)
                {
                    if (isVisible()) // otherwise it's still starting up, with no position of its own yet
                        settings.setValue ("window", getWindowStateAsString());
                    setUsingNativeTitleBar (false);
                    desktop.setKioskModeComponent (this, false);
                }
                else
                {
                    desktop.setKioskModeComponent (nullptr);
                    setUsingNativeTitleBar (true);
                    if (! restoreWindowStateFromString (settings.getValue ("window")))
                        centreWithSize (1152, 648);
                }
            }
            component->setFullScreen (on);
            component->grabKeyboardFocus();
        }

        void closeButtonPressed() override { getInstance()->systemRequestedQuit(); }

    private:
        juce::PropertiesFile& settings;
        MainComponent* component = nullptr;
        bool borderless = false;
    };

    std::unique_ptr<juce::PropertiesFile> settings;
    std::unique_ptr<juce::FileLogger> logger;
    std::unique_ptr<MainWindow> window;
    juce::File newVersion; // to start once this one has closed
};

START_JUCE_APPLICATION (GuitarRackApplication)
