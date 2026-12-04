#include "SFXComponent.hpp"

void SFXComponent::destroy()
{
    stopSFX();
}

void SFXComponent::registerSFX(SFXId sfx)
{
    aegis::audio::registerSFX(sfx);
}

void SFXComponent::playSFX(SFXId sfx, int volume, int panning)
{
    stopSFX();
    aegis::audio::playSFX(sfx, volume, panning);
}

void SFXComponent::stopSFX()
{
    aegis::audio::stopSFX();
}
