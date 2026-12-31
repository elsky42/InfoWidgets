#pragma once

#include <optional>
#include <string>

#include "PairedWidget.h"
#include "SummonSlots.h"

namespace InfoWidgets
{
    class SummonsMixin
    {
    protected:
        std::optional<std::string> summonsText() const;
        void loadSettings(const toml::table &root, const std::string &section);
        void saveSettings(toml::table &root, const std::string &section);
        bool renderSettings();

        std::optional<SummonType> _type;

    private:
        bool _hideWhenZero{false};
        bool _hideWhenOneType{false};
    };

    template <class Base>
    class SummonsWidget : public PairedWidget<Base, SummonsMixin>
    {
    public:
        std::string widgetConfigName() override { return _name; }

    protected:
        SummonsWidget(std::string name, std::optional<SummonType> type) : _name(std::move(name)) { this->_type = type; }

        bool hasStatusColors() const override { return false; }
        float pollingIntervalSeconds() const override { return 0.25f; }

    private:
        std::string _name;
    };

    class SummonsTextWidget final : public SummonsWidget<TextWidget>
    {
    public:
        SummonsTextWidget(std::string name, std::optional<SummonType> type) : SummonsWidget(std::move(name), type) {}
        std::string layoutSample() const override { return "0 / 0"; }
        void update() override;
    };

    class SummonsIconWidget final : public SummonsWidget<IconWidget>
    {
    public:
        SummonsIconWidget(std::string name, std::optional<SummonType> type, const char *icon);
        void update() override;
    };
}
