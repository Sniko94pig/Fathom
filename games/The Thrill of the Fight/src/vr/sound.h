#pragma once

namespace vrsound {

enum class Cue { Press, Open, Close };

bool Create();
void Play(Cue cue, float volume);
void Destroy();

}
