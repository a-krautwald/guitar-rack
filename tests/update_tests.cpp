#include "app/Updater.h"

#include <iostream>

/** Usage: update_tests <Guitar Rack.exe> <package.zip>. Runs a copy of the app, has it replaced by the package while it's
    running, and starts it again. Also downloads a published version, to see that the connection works. */
namespace
{
int failures = 0;

void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "ok   " : "FAIL ") << what << std::endl;
    failures += ok ? 0 : 1;
}

Updater::Status waitFor (const Updater& updater)
{
    for (;;)
    {
        const auto s = updater.status();
        if (s.state != Updater::State::checking && s.state != Updater::State::downloading)
            return s;
        juce::Thread::sleep (50);
    }
}

void testReplacingTheRunningApp (const juce::File& built, const juce::File& package)
{
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("rack update test", "");
    const auto app = folder.getChildFile ("Guitar Rack.exe"), previous = Updater::previousVersionOf (app);
    folder.createDirectory();
    check (built.copyFileTo (app), "a copy of the app");

    juce::MemoryBlock zip;
    package.loadFileAsData (zip);
    {
        juce::ChildProcess running;
        check (running.start (juce::StringArray { app.getFullPathName() }, 0), "is started");
        juce::Thread::sleep (6000);
        check (running.isRunning(), "and stays open");

        const auto replaced = Updater::replace (app, zip);
        check (replaced.wasOk(), "it can be replaced while it's running " + replaced.getErrorMessage());
        check (running.isRunning() && previous.existsAsFile() && app.existsAsFile(), "and goes on running");
        check (! previous.deleteFile(), "as the previous version, which Windows holds on to");
        running.kill();
        running.waitForProcessToFinish (10000);
    }

    juce::ChildProcess updated;
    check (updated.start (juce::StringArray { app.getFullPathName(), "--after-update", "1" }, 0), "the new version starts");
    juce::Thread::sleep (6000);
    check (updated.isRunning(), "and stays open");
    check (! previous.exists(), "and clears away the previous one");
    updated.kill();
    updated.waitForProcessToFinish (10000);
    juce::Thread::sleep (500);
    folder.deleteRecursively();
}

void testWaitingForThePreviousVersion()
{
   #if JUCE_WINDOWS
    // Something that closes by itself after about three seconds
    juce::ChildProcess other;
    check (other.start (juce::StringArray { "powershell", "-NoProfile", "-Command", "$PID; Start-Sleep 3" }), "another program is running");
    char line[16] {};
    for (int i = 0; i < 15 && other.readProcessOutput (line + i, 1) == 1 && line[i] != '\n'; ++i) {}
    const auto before = juce::Time::getMillisecondCounter();
    Updater::waitForPreviousVersion ({ "--after-update", juce::String (line).trim() });
    const auto waited = juce::Time::getMillisecondCounter() - before;
    check (waited > 1500 && waited < 14000 && ! other.isRunning(), "a new version waits until it has closed: " + juce::String (waited) + " ms");
   #endif
}

void testDownloading()
{
    Updater updater;
    const Updater::Release published { "0.14.0", "2b03136f1801cfe3e9d50775948d6e105f5eb955645b8c9c3f2c5ef588f2589b", 5004843 };
    juce::MemoryBlock zip;
    juce::int64 seen = 0;
    const auto fetched = updater.fetch (published.zipUrl(), zip, published.size, [&seen] (juce::int64 bytes) { seen = bytes; return true; });
    check (fetched.wasOk() && seen == published.size && Updater::verify (published, zip).wasOk(), "a published version downloads and is genuine " + fetched.getErrorMessage());

    zip.reset();
    check (updater.fetch (published.zipUrl(), zip, 1000000, [] (juce::int64) { return true; }).failed(), "a download that's larger than it should be is stopped");
    for (const auto* url : { "http://github.com/a-krautwald/guitar-rack", "https://example.com/", "https://github.com.example.com/", "https://github.com@example.com/", "https://evilgithubusercontent.com/" })
        check (updater.fetch (url, zip, 1000000, [] (juce::int64) { return true; }).failed(), juce::String ("nothing is fetched from ") + url);

    // The number of questions is limited for everyone on the same connection, and build machines share theirs.
    updater.currentVersion = "0.1.0";
    updater.check();
    const auto s = waitFor (updater);
    if (s.error.contains ("busy"))
        std::cout << "skip GitHub has had too many questions from this machine" << std::endl;
    else
        check (s.state == Updater::State::available, "GitHub's own answer is understood: " + s.release.version + s.error);
}
} // namespace

int main (int argc, char* argv[])
{
    if (argc < 3)
        return 1;
    const auto file = [] (const char* path) { return juce::File::getCurrentWorkingDirectory().getChildFile (path); };
    testReplacingTheRunningApp (file (argv[1]), file (argv[2]));
    testWaitingForThePreviousVersion();
    testDownloading();
    std::cout << (failures == 0 ? "all passed" : juce::String (failures) + " failed") << std::endl;
    return failures == 0 ? 0 : 1;
}
