// The standalone app reuses JUCE's audio/MIDI device manager: device, channels, sample rate, buffer size and MIDI inputs.
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#include "AudioSettings.h"
namespace firm {
bool isStandalone() { return juce::JUCEApplicationBase::isStandaloneApp() && juce::PluginHostType::getPluginLoadedAs() == juce::AudioProcessor::wrapperType_Standalone; }
void showAudioSettings() { if (isStandalone()) if (auto* h = juce::StandalonePluginHolder::getInstance()) h->showAudioSettingsDialog(); }
}
