#pragma once
#include "Widgets.h"
namespace strega::ui
{
class ArpeggiatorPanel : public Panel
{
public:
    explicit ArpeggiatorPanel (StregaProcessor&); void resized() override;
private:
    Toggle &on, &hold, &latch; Choice &mode, &rate, &pattern, &dir, &len, &oct; std::array<Knob*, 8> k;
};
}
