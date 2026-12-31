#pragma once

#include "BaseTextWidget.h"

namespace InfoWidgets
{
    template <class Base, class Shared>
    class PairedWidget : public Base, public Shared
    {
    public:
        void configure(const toml::table &root) override
        {
            Base::configure(root);
            loadShared(root, this->widgetConfigName());
        }

        void saveConfig(toml::table &root) override
        {
            Base::saveConfig(root);
            saveShared(root, this->widgetConfigName());
        }

        void loadShared(const toml::table &root, const std::string &section) override { Shared::loadSettings(root, section); }
        void saveShared(toml::table &root, const std::string &section) override { Shared::saveSettings(root, section); }

    protected:
        bool hasSharedConfig() const override { return true; }
        bool hasStatusColors() const override { return true; }
        bool renderSharedConfig() override { return Shared::renderSettings(); }
    };
}
