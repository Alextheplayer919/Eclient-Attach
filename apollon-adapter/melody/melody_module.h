#pragma once
// Melody module framework, ported for the E-Client special edition.
//
// Source: Melody PC client (MelodyV2/Client/ModuleManager/Modules/Module.h).
// Kept from Melody: Category/Setting enums, the SettingValue union trick,
// Setting storage, addSlider/addBoolCheck/addEnumSetting/addColorPicker and
// the module event entry points (onEnable/onDisable/onNormalTick/onSendPacket).
// Dropped from Melody: the ClickGUI coupling, config JSON, keybinds and the
// render-utility includes (UIColor/ImGuiUtils/RenderUtils are PC-only).
//
// This header is self-contained standard C++ (host-tested by
// tests/melody_module_test.cpp). Tree types arrive as void*; the concrete
// casts happen in melody_sdk.h / melody_killaura.h / melody_fly.h, which are
// only ever included from main.cpp AFTER hook_classes.h / variables.h — the
// Apollon tree headers have no include guards and must not be re-included.

#include <string>
#include <vector>
#include <algorithm>

namespace melody {

enum class Category {
    COMBAT = 0,
    MISC = 1,
    RENDER = 2,
    MOVEMENT = 3,
    PLAYER = 4,
    CLIENT = 5,
    UNKNOWN = 6
};

enum class SettingType {
    BOOL,
    SLIDER,
    ENUM,
    COLOR
};

enum class ValueType {
    FLOAT_T,
    INT_T,
    COLOR_T
};

// Melody's SettingValue: a raw union reinterpreted over the module's own
// member storage. Kept verbatim (trivial types only).
struct SettingValue {
    union {
        float _float;
        int _int;
        bool _bool;
    };
};

struct Setting {
    std::string settingName;
    std::string description;
    SettingType settingType;
    ValueType valueType;
    SettingValue* valuePtr = nullptr;
    SettingValue* minValue = nullptr;
    SettingValue* maxValue = nullptr;
    float* colorPtr = nullptr;  // Melody's UIColor flattened to rgba float[4]
    int* enumValue = nullptr;
    std::vector<std::string> enumList;
    bool extended = false;
    ~Setting() {
        delete minValue;
        delete maxValue;
    }
};

class Module {
public:
    Module(const std::string& mName, const std::string& des, Category c = Category::UNKNOWN)
        : moduleName(mName), description(des), category(c) {}
    virtual ~Module() {
        for (Setting* s : settingList) delete s;
    }

    inline const std::string& getName() const { return moduleName; }
    inline const std::string& getDescription() const { return description; }
    inline const Category& getCategory() const { return category; }
    inline std::vector<Setting*>* getSettings() { return &settingList; }

    inline bool isEnabled() const { return enabled; }
    inline void setEnabled(bool on) {
        if (enabled == on) return;
        enabled = on;
        if (on) onEnable(); else onDisable();
    }

    // Event entry points. Melody passed Actor*/Packet*; the mobile tree's
    // actor types are single-TU internals, so the port keeps the signatures
    // as void* and the modules cast locally.
    virtual void onEnable() {}
    virtual void onDisable() {}
    virtual void onNormalTick(void* localPlayer) { (void)localPlayer; }
    virtual void onSendPacket(void* packet, bool& shouldCancel) {
        (void)packet; (void)shouldCancel;
    }

protected:
    // Verbatim from Melody's Module.h (cast-through-union storage).
    template<typename T>
    void addSlider(const std::string& sliderName, const std::string& des, ValueType vlType, T* valuePtr, T min, T max) {
        Setting* setting = new Setting();
        setting->settingName = sliderName;
        setting->description = des;
        setting->settingType = SettingType::SLIDER;
        setting->valueType = vlType;
        setting->valuePtr = (SettingValue*)(valuePtr);
        setting->minValue = (SettingValue*)(new T(min));
        setting->maxValue = (SettingValue*)(new T(max));
        this->settingList.push_back(setting);
    }
    void addBoolCheck(const std::string& name, const std::string& des, bool* boolPtr) {
        Setting* setting = new Setting();
        setting->settingName = name;
        setting->description = des;
        setting->settingType = SettingType::BOOL;
        setting->valueType = ValueType::FLOAT_T;
        setting->valuePtr = (SettingValue*)(boolPtr);
        this->settingList.push_back(setting);
    }
    void addEnumSetting(const std::string& name, const std::string& des, const std::vector<std::string>& enumList, int* defaultValue) {
        Setting* setting = new Setting();
        setting->settingName = name;
        setting->description = des;
        setting->settingType = SettingType::ENUM;
        setting->valueType = ValueType::INT_T;
        setting->enumValue = defaultValue;
        setting->enumList = enumList;
        this->settingList.push_back(setting);
    }
    void addColorPicker(const std::string& name, const std::string& des, float* rgba4) {
        Setting* setting = new Setting();
        setting->settingName = name;
        setting->description = des;
        setting->settingType = SettingType::COLOR;
        setting->valueType = ValueType::COLOR_T;
        setting->colorPtr = rgba4;
        this->settingList.push_back(setting);
    }

private:
    std::string moduleName;
    std::string description;
    Category category;
    bool enabled = false;
    std::vector<Setting*> settingList;
};

} // namespace melody
