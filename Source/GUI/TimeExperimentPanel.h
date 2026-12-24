#pragma once
#include "Widgets.h"
namespace strega::ui
{
class TimeExperimentPanel : public Panel
{
public:
    explicit TimeExperimentPanel (StregaProcessor&); void resized() override;
private:
    Toggle &power, &freeze, &infinite; std::array<Knob*, 5> keys; Tabs tabs; std::array<std::unique_ptr<Panel>, 3> pages;
};
}
