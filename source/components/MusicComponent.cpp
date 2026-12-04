#include "MusicComponent.hpp"
#include "core/logger.hpp"
#include "utils/IOUtils.hpp"

void MusicComponent::destroy(entt::registry& registry)
{
    stopMusic(registry);
}

void MusicComponent::registerMusic(entt::registry& registry,
                                   const std::string& filename,
                                   ae::q20_12_t loopStartTime,
                                   ae::q20_12_t loopEndTime)
{
    if (filename.empty())
    {
        logMessage(LogSeverity::WARNING, "Empty filename for audio track");
        return;
    }
    std::string path = aegis::io::getBasePath() + "music/" + filename + ".qoa";
    logMessage(LogSeverity::DEBUG, "Registering music: " + filename);
    aegis::audio::registerAudio(registry, path, loopStartTime, loopEndTime);
}

void MusicComponent::playMusic()
{
    aegis::audio::playAudio();
}

void MusicComponent::pauseMusic()
{
    aegis::audio::pauseAudio();
}

void MusicComponent::stopMusic(entt::registry& registry)
{
    aegis::audio::stopAudio(registry);
}
