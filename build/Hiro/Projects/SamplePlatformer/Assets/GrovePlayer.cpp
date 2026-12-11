#include <Hiro/Component.h>
#include <format>

HIRO_BEGIN_PLAY_COMPONENT_WITH_VALUE(GrovePlayer)
{
    log("Native component started on the grove player.");
    log(std::format("Native component value: {}", value).c_str());
}
