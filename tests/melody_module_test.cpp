// Host test for the ported Melody module framework (self-contained header).
#include "../apollon-adapter/melody/melody_module.h"
#include <cassert>
#include <cstdio>

using namespace melody;

static int g_enableCount = 0, g_disableCount = 0, g_tickCount = 0;

class TestModule : public Module {
public:
    float speed = 4.f;
    int mode = 0;
    bool flag = false;
    float color[4] = {1.f, 0.f, 0.f, 1.f};

    TestModule() : Module("Test", "test module", Category::MOVEMENT) {
        addSlider<float>("Speed", "d", ValueType::FLOAT_T, &speed, 0.f, 20.f);
        addSlider<int>("Delay", "d", ValueType::INT_T, &mode, 0, 20);
        addBoolCheck("Flag", "d", &flag);
        addEnumSetting("Mode", "d", {"A", "B"}, &mode);
        addColorPicker("Color", "d", color);
    }

    void onEnable() override { g_enableCount++; }
    void onDisable() override { g_disableCount++; }
    void onNormalTick(void* actor) override { (void)actor; g_tickCount++; }
};

int main() {
    TestModule module;
    assert(module.getName() == "Test");
    assert(module.getDescription() == "test module");
    assert(module.getCategory() == Category::MOVEMENT);
    assert(!module.isEnabled());
    assert(module.getSettings()->size() == 5);

    // Slider storage points at the module's own members through the union.
    Setting* speed = (*module.getSettings())[0];
    assert(speed->settingType == SettingType::SLIDER);
    assert(speed->valueType == ValueType::FLOAT_T);
    assert(&speed->valuePtr->_float == &module.speed);
    assert(speed->minValue->_float == 0.f);
    assert(speed->maxValue->_float == 20.f);

    // Enum setting stores the enum index pointer and the label list verbatim.
    Setting* mode = (*module.getSettings())[3];
    assert(mode->settingType == SettingType::ENUM);
    assert(mode->enumValue == &module.mode);
    assert(mode->enumList.size() == 2 && mode->enumList[1] == "B");

    // Color setting is a flat rgba float[4].
    Setting* color = (*module.getSettings())[4];
    assert(color->settingType == SettingType::COLOR);
    assert(color->colorPtr == module.color);

    // Toggle lifecycle: enable/disable fire exactly once per transition.
    module.setEnabled(true);
    assert(module.isEnabled() && g_enableCount == 1 && g_disableCount == 0);
    module.setEnabled(true);  // no-op
    assert(g_enableCount == 1);
    module.setEnabled(false);
    assert(!module.isEnabled() && g_disableCount == 1);

    // The event entry point is dispatchable through the base interface.
    Module* base = &module;
    base->onNormalTick(nullptr);
    assert(g_tickCount == 1);

    // Settings are released with the module (no crash under the test run).
    {
        TestModule scoped;
        scoped.setEnabled(true);
        scoped.setEnabled(false);
    }

    std::printf("Melody module framework test passed\n");
    return 0;
}
