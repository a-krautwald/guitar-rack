#include "MainComponent.h"

class GuitarRackApplication final : public juce::JUCEApplication
{
public:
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
    }

    void systemRequestedQuit() override { quit(); }

private:
    class MainWindow final : public juce::DocumentWindow
    {
    public:
        explicit MainWindow (juce::PropertiesFile& settings)
            : DocumentWindow (JUCE_APPLICATION_NAME_STRING, juce::Colour (0xff161518), minimiseButton | closeButton)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent (settings, std::make_unique<juce::AudioDeviceManager>()), true);
            setResizable (false, false);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }

        void closeButtonPressed() override { getInstance()->systemRequestedQuit(); }
    };

    std::unique_ptr<juce::PropertiesFile> settings;
    std::unique_ptr<juce::FileLogger> logger;
    std::unique_ptr<MainWindow> window;
};

START_JUCE_APPLICATION (GuitarRackApplication)
