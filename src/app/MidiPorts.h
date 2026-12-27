#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

/** The MIDI controllers that are plugged in.

    On Windows a controller can often be used by one program at a time, so only those that are needed are opened, and none at all
    until MIDI is used for the first time.
*/
class MidiPorts final : private juce::MidiInputCallback,
                        private juce::AsyncUpdater
{
public:
    ~MidiPorts() override
    {
        changes.reset();
        inputs.clear(); // nothing arrives after this
        cancelPendingUpdate();
    }

    /** Both of these are called on the message thread. */
    std::function<void (const juce::String& device, const juce::MidiMessage&)> onMessage;
    std::function<void()> onChange;

    /** Which controllers to listen to: these, or everything there is. */
    void use (bool everything, const juce::StringArray& names, bool withLights)
    {
        useAll = everything;
        wanted = names;
        useOutputs = withLights;
        update();
    }

    juce::StringArray connected() const
    {
        juce::StringArray names;
        for (auto& i : inputs)
            names.addIfNotAlreadyThere (nameOf (i->getName()));
        return names;
    }

    /** Plugged in, but they didn't open. */
    const juce::StringArray& unavailable() const { return failed; }

    void send (const juce::String& device, const juce::MidiMessage& m)
    {
        for (auto& o : outputs)
            if (nameOf (o->getName()) == device)
                o->sendMessageNow (m);
    }

    /** Windows calls the same controller "2- Name" when it's plugged in elsewhere. */
    static juce::String nameOf (const juce::String& portName)
    {
        const auto rest = portName.fromFirstOccurrenceOf ("- ", false, false);
        const auto number = portName.upToFirstOccurrenceOf ("- ", false, false);
        return rest.isNotEmpty() && number.isNotEmpty() && number.containsOnly ("0123456789") ? rest : portName;
    }

private:
    void update()
    {
        const auto before = connected();
        const auto failedBefore = std::exchange (failed, {});
        if (! useAll && wanted.isEmpty())
        {
            changes.reset();
            inputs.clear();
            outputs.clear();
        }
        else
        {
            if (! isWatching())
                changes = std::make_unique<juce::MidiDeviceListConnection> (juce::MidiDeviceListConnection::make ([this] { update(); }));
            open (inputs, true, [this] (const juce::String& id)
            {
                auto port = juce::MidiInput::openDevice (id, this);
                if (port != nullptr)
                    port->start();
                return port;
            });
            open (outputs, useOutputs, [] (const juce::String& id) { return juce::MidiOutput::openDevice (id); });
        }
        if (onChange && (connected() != before || failed != failedBefore))
            onChange();
    }

    bool isWatching() const { return changes != nullptr; }

    template <typename Port, typename Open>
    void open (std::vector<std::unique_ptr<Port>>& ports, bool isNeeded, Open&& openPort)
    {
        const auto available = Port::getAvailableDevices();
        const auto isWanted = [&] (const juce::MidiDeviceInfo& d)
        {
            const auto name = nameOf (d.name);
            return isNeeded && (std::is_same_v<Port, juce::MidiOutput> ? wanted.contains (name) : useAll || wanted.contains (name));
        };
        std::erase_if (ports, [&] (auto& p)
        {
            return std::none_of (available.begin(), available.end(), [&] (auto& d) { return d.identifier == p->getIdentifier() && isWanted (d); });
        });
        for (const auto& d : available)
        {
            if (! isWanted (d) || std::any_of (ports.begin(), ports.end(), [&] (auto& p) { return p->getIdentifier() == d.identifier; }))
                continue;
            if (auto port = openPort (d.identifier))
                ports.push_back (std::move (port));
            else if (std::is_same_v<Port, juce::MidiInput>)
                failed.addIfNotAlreadyThere (nameOf (d.name));
        }
    }

    void handleIncomingMidiMessage (juce::MidiInput* source, const juce::MidiMessage& m) override
    {
        if (m.getChannel() == 0) // clock and the like, which some controllers never stop sending
            return;
        {
            const juce::ScopedLock sl (lock);
            arrived.emplace_back (nameOf (source->getName()), m);
        }
        triggerAsyncUpdate();
    }

    void handleAsyncUpdate() override
    {
        std::vector<std::pair<juce::String, juce::MidiMessage>> messages;
        {
            const juce::ScopedLock sl (lock);
            messages.swap (arrived);
        }
        for (const auto& [device, m] : messages)
            if (onMessage)
                onMessage (device, m);
    }

    bool useAll = false, useOutputs = false;
    juce::StringArray wanted, failed;
    juce::CriticalSection lock;
    std::vector<std::pair<juce::String, juce::MidiMessage>> arrived;
    std::unique_ptr<juce::MidiDeviceListConnection> changes;
    std::vector<std::unique_ptr<juce::MidiInput>> inputs;
    std::vector<std::unique_ptr<juce::MidiOutput>> outputs;
};
