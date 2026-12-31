#include "PluginHUD.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "PCH.h"
#include "AttackSpeedWidget.h"
#include "CarryWeightWidget.h"
#include "ChargeWidget.h"
#include "ConfigUi.h"
#include "D3DRenderer.h"
#include "FlatRegenCache.h"
#include "FoodWidget.h"
#include "GeneralConfig.h"
#include "IconsFontAwesome6.h"
#include "LightWidget.h"
#include "HealthRegenWidget.h"
#include "MagickaRegenWidget.h"
#include "MassWidget.h"
#include "MovementSpeedWidget.h"
#include "NoiseWidget.h"
#include "ResistWidget.h"
#include "SafeFile.h"
#include "SeptimWidget.h"
#include "ShoutCooldownWidget.h"
#include "SleepWidget.h"
#include "SpellCostWidget.h"
#include "SpellPowerWidget.h"
#include "StaminaRegenWidget.h"
#include "SummonsWidget.h"
#include "TimeOfDayWidget.h"
#include "ToxicityWidget.h"
#include "VampireStageWidget.h"
#include "Version.h"
#include "WidgetLayout.h"

namespace InfoWidgets::PluginHUD
{

    constexpr auto configFile = "Data/SKSE/Plugins/InfoWidgets.toml";
    static toml::table config;

    static GeneralConfig generalConfig;
    static bool unsavedChanges = false;
    static std::string saveStatus;

    static NoiseTextWidget noiseTextWidget;
    static NoiseIconWidget noiseIconWidget;
    static LightTextWidget lightTextWidget;
    static LightIconWidget lightIconWidget;
    static MainCourseTextWidget mainCourseTextWidget;
    static SnackTextWidget snackTextWidget;
    static DrinkTextWidget drinkTextWidget;
    static FoodIconWidget foodIconWidget;
    static VampireStageTextWidget vampireStageTextWidget;
    static VampireStageIconWidget vampireStageIconWidget;
    static MainHandAttackSpeedTextWidget mainHandAttackSpeedTextWidget;
    static OffHandAttackSpeedTextWidget offHandAttackSpeedTextWidget;
    static MainHandAttackSpeedIconWidget mainHandAttackSpeedIconWidget;
    static OffHandAttackSpeedIconWidget offHandAttackSpeedIconWidget;
    static ToxicityTextWidget toxicityTextWidget;
    static ToxicityIconWidget toxicityIconWidget;
    static MagickaRegenTextWidget magickaRegenTextWidget;
    static MagickaRegenIconWidget magickaRegenIconWidget;
    static HealthRegenTextWidget healthRegenTextWidget;
    static HealthRegenIconWidget healthRegenIconWidget;
    static StaminaRegenTextWidget staminaRegenTextWidget;
    static StaminaRegenIconWidget staminaRegenIconWidget;
    static MagicResistTextWidget magicResistTextWidget;
    static MagicResistIconWidget magicResistIconWidget;
    static FireResistTextWidget fireResistTextWidget;
    static FireResistIconWidget fireResistIconWidget;
    static FrostResistTextWidget frostResistTextWidget;
    static FrostResistIconWidget frostResistIconWidget;
    static ShockResistTextWidget shockResistTextWidget;
    static ShockResistIconWidget shockResistIconWidget;
    static PoisonResistTextWidget poisonResistTextWidget;
    static PoisonResistIconWidget poisonResistIconWidget;
    static DiseaseResistTextWidget diseaseResistTextWidget;
    static DiseaseResistIconWidget diseaseResistIconWidget;
    static ArmorRatingTextWidget armorRatingTextWidget;
    static ArmorRatingIconWidget armorRatingIconWidget;
    static MovementSpeedTextWidget movementSpeedTextWidget;
    static MovementSpeedIconWidget movementSpeedIconWidget;
    static CarryWeightTextWidget carryWeightTextWidget;
    static CarryWeightIconWidget carryWeightIconWidget;
    static SeptimTextWidget septimTextWidget;
    static SeptimIconWidget septimIconWidget;
    static SpellPowerTextWidget spellPowerTextWidget;
    static SpellPowerIconWidget spellPowerIconWidget;
    static SleepIconWidget sleepIconWidget;
    static ShoutCooldownTextWidget shoutCooldownTextWidget;
    static ShoutCooldownIconWidget shoutCooldownIconWidget;
    static MainHandChargeTextWidget mainHandChargeTextWidget;
    static OffHandChargeTextWidget offHandChargeTextWidget;
    static MainHandChargeIconWidget mainHandChargeIconWidget;
    static OffHandChargeIconWidget offHandChargeIconWidget;
    static TimeOfDayTextWidget timeOfDayTextWidget;
    static TimeOfDayIconWidget timeOfDayIconWidget;
    static MassTextWidget massTextWidget;
    static MassIconWidget massIconWidget;
    static MainHandHealthCostTextWidget mainHandHealthCostTextWidget;
    static OffHandHealthCostTextWidget offHandHealthCostTextWidget;
    static MainHandStaminaCostTextWidget mainHandStaminaCostTextWidget;
    static OffHandStaminaCostTextWidget offHandStaminaCostTextWidget;
    static MainHandMagickaCostTextWidget mainHandMagickaCostTextWidget;
    static OffHandMagickaCostTextWidget offHandMagickaCostTextWidget;
    static SummonsTextWidget undeadSummonsTextWidget{"UndeadSummonsTextWidget", SummonType::Undead};
    static SummonsIconWidget undeadSummonsIconWidget{"UndeadSummonsIconWidget", SummonType::Undead, ICON_FA_SKULL};
    static SummonsTextWidget daedraSummonsTextWidget{"DaedraSummonsTextWidget", SummonType::Daedra};
    static SummonsIconWidget daedraSummonsIconWidget{"DaedraSummonsIconWidget", SummonType::Daedra, ICON_FA_DUNGEON};
    static SummonsTextWidget spiritSummonsTextWidget{"SpiritSummonsTextWidget", SummonType::Spirit};
    static SummonsIconWidget spiritSummonsIconWidget{"SpiritSummonsIconWidget", SummonType::Spirit, ICON_FA_GHOST};
    static SummonsTextWidget illusionSummonsTextWidget{"IllusionSummonsTextWidget", SummonType::Illusion};
    static SummonsIconWidget illusionSummonsIconWidget{"IllusionSummonsIconWidget", SummonType::Illusion, ICON_FA_MASK};
    static SummonsTextWidget totalSummonsTextWidget{"TotalSummonsTextWidget", std::nullopt};
    static SummonsIconWidget totalSummonsIconWidget{"TotalSummonsIconWidget", std::nullopt, ICON_FA_LAYER_GROUP};

    static std::vector<Widget *> widgets = {
        &noiseTextWidget,
        &noiseIconWidget,
        &lightTextWidget,
        &lightIconWidget,
        &mainCourseTextWidget,
        &snackTextWidget,
        &drinkTextWidget,
        &foodIconWidget,
        &vampireStageTextWidget,
        &vampireStageIconWidget,
        &mainHandAttackSpeedTextWidget,
        &offHandAttackSpeedTextWidget,
        &mainHandAttackSpeedIconWidget,
        &offHandAttackSpeedIconWidget,
        &toxicityTextWidget,
        &toxicityIconWidget,
        &magickaRegenTextWidget,
        &magickaRegenIconWidget,
        &healthRegenTextWidget,
        &healthRegenIconWidget,
        &staminaRegenTextWidget,
        &staminaRegenIconWidget,
        &magicResistTextWidget,
        &magicResistIconWidget,
        &fireResistTextWidget,
        &fireResistIconWidget,
        &frostResistTextWidget,
        &frostResistIconWidget,
        &shockResistTextWidget,
        &shockResistIconWidget,
        &poisonResistTextWidget,
        &poisonResistIconWidget,
        &diseaseResistTextWidget,
        &diseaseResistIconWidget,
        &armorRatingTextWidget,
        &armorRatingIconWidget,
        &movementSpeedTextWidget,
        &movementSpeedIconWidget,
        &carryWeightTextWidget,
        &carryWeightIconWidget,
        &septimTextWidget,
        &septimIconWidget,
        &spellPowerTextWidget,
        &spellPowerIconWidget,
        &sleepIconWidget,
        &shoutCooldownTextWidget,
        &shoutCooldownIconWidget,
        &mainHandChargeTextWidget,
        &offHandChargeTextWidget,
        &mainHandChargeIconWidget,
        &offHandChargeIconWidget,
        &timeOfDayTextWidget,
        &timeOfDayIconWidget,
        &massTextWidget,
        &massIconWidget,
        &mainHandHealthCostTextWidget,
        &offHandHealthCostTextWidget,
        &mainHandStaminaCostTextWidget,
        &offHandStaminaCostTextWidget,
        &mainHandMagickaCostTextWidget,
        &offHandMagickaCostTextWidget,
        &undeadSummonsTextWidget,
        &undeadSummonsIconWidget,
        &daedraSummonsTextWidget,
        &daedraSummonsIconWidget,
        &spiritSummonsTextWidget,
        &spiritSummonsIconWidget,
        &illusionSummonsTextWidget,
        &illusionSummonsIconWidget,
        &totalSummonsTextWidget,
        &totalSummonsIconWidget};

    static bool saveConfig()
    {
        generalConfig.saveConfig(config);
        for (auto *widget : widgets)
        {
            widget->saveConfig(config);
        }
        WidgetLayout::saveConfig(config);

        std::ostringstream text;
        text << config;
        if (const auto error = SafeFile::write(configFile, text.str()))
        {
            SKSE::log::error("Failed to write config file {}: {}", configFile, error.message());
            return false;
        }
        SKSE::log::info("Wrote file {}", configFile);
        return true;
    }

    static float footerHeight()
    {
        return ImGuiMCP::ImGui::GetFrameHeightWithSpacing() + ImGuiMCP::ImGui::GetStyle()->ItemSpacing.y * 2.0f;
    }

    static void renderReloadPopup()
    {
        auto *viewport = ImGuiMCP::ImGui::GetMainViewport();
        ImGuiMCP::ImGui::SetNextWindowPos(ImGuiMCP::ImVec2(viewport->Pos.x + viewport->Size.x * 0.5f,
                                                           viewport->Pos.y + viewport->Size.y * 0.5f),
                                          ImGuiMCP::ImGuiCond_Appearing, ImGuiMCP::ImVec2(0.5f, 0.5f));
        if (!ImGuiMCP::ImGui::BeginPopupModal("Reload saved?", nullptr, ImGuiMCP::ImGuiWindowFlags_AlwaysAutoResize))
            return;

        ImGuiMCP::ImGui::TextUnformatted("This replaces your current settings with the saved ones.");
        ImGuiMCP::ImGui::Separator();
        if (ImGuiMCP::ImGui::Button("Reload"))
        {
            const bool loaded = LoadConfig();
            unsavedChanges = unsavedChanges && !loaded;
            saveStatus = loaded ? "Saved settings loaded" : "Could not load the saved settings, see the log";
            ImGuiMCP::ImGui::CloseCurrentPopup();
        }
        ImGuiMCP::ImGui::SetItemDefaultFocus();
        ImGuiMCP::ImGui::SameLine();
        if (ImGuiMCP::ImGui::Button("Cancel"))
            ImGuiMCP::ImGui::CloseCurrentPopup();
        ImGuiMCP::ImGui::EndPopup();
    }

    static void renderFooter(bool changed, const std::string &message = {})
    {
        if (changed)
        {
            unsavedChanges = true;
            saveStatus.clear();
        }
        if (!message.empty())
            saveStatus = unsavedChanges ? message + ". Unsaved changes" : message;

        ImGuiMCP::ImGui::Separator();
        ImGuiMCP::ImGui::AlignTextToFramePadding();
        ImGuiMCP::ImGui::TextUnformatted(!saveStatus.empty() ? saveStatus.c_str()
                                         : unsavedChanges    ? "Unsaved changes"
                                                             : "All changes saved");

        const float spacing = ImGuiMCP::ImGui::GetStyle()->ItemSpacing.x;
        ImGuiMCP::ImGui::SameLine();
        ConfigUi::rightAligned(ConfigUi::buttonWidth("Reload saved") + spacing + ConfigUi::buttonWidth("Save"));
        if (ImGuiMCP::ImGui::Button("Reload saved"))
            ImGuiMCP::ImGui::OpenPopup("Reload saved?");
        ImGuiMCP::ImGui::SameLine();
        if (ImGuiMCP::ImGui::Button("Save"))
        {
            const bool saved = saveConfig();
            unsavedChanges = unsavedChanges && !saved;
            saveStatus = saved ? "" : "Could not save, see the log";
        }
        renderReloadPopup();
    }

    static void renderHudPage()
    {
        const bool changed = WidgetLayout::renderConfig(footerHeight());
        renderFooter(changed, WidgetLayout::takeMessage());
    }

    static void renderGeneralPage()
    {
        const bool changed = generalConfig.renderConfig(config);
        if (changed)
            WidgetLayout::markDirty();
        renderFooter(changed);
    }

    static void renderAbout()
    {
        ImGuiMCP::ImGui::Text("Version: %s", Plugin::Version.string(".").c_str());
    }

    // CommonLibSSE-NG's IMenu::UsesCursor()/UsesBlurredBackground() test each
    // other's flag, so the flag is checked directly here.
    static bool AnyCursorMenuOpen(RE::UI *ui)
    {
        RE::BSSpinLockGuard guard(ui->processMessagesLock);
        for (const auto &menu : ui->menuStack)
        {
            if (!menu)
                continue;
            if (menu->menuFlags.all(RE::UI_MENU_FLAGS::kAlwaysOpen))
                continue;
            if (menu->menuFlags.all(RE::UI_MENU_FLAGS::kUsesCursor))
                return true;
        }
        return false;
    }

    static bool ShouldDisplay()
    {
        auto *player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->GetParentCell())
            return false;

        if (player->IsDead())
            return false;

        auto *ui = RE::UI::GetSingleton();
        if (!ui)
            return false;

        if (!ui->IsMenuOpen(RE::HUDMenu::MENU_NAME))
            return false;

        if (!ui->IsShowingMenus())
            return false;

        if (SKSEMenuFramework::IsAnyBlockingWindowOpened())
            return true;

        return !ui->GameIsPaused() &&
               !ui->IsItemMenuOpen() &&
               !ui->IsApplicationMenuOpen() &&
               !ui->IsModalMenuOpen() &&
               !ui->IsMenuOpen(RE::MapMenu::MENU_NAME) &&
               !ui->IsMenuOpen(RE::LoadWaitSpinner::MENU_NAME) &&
               !ui->IsMenuOpen(RE::TweenMenu::MENU_NAME) &&
               !ui->IsMenuOpen(RE::Console::MENU_NAME) &&
               !ui->IsMenuOpen("BSGamepadCamera") &&
               !ui->IsMenuOpen("SystemMenu") &&
               !ui->IsMenuOpen(RE::JournalMenu::MENU_NAME) &&
               !ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME) &&
               !ui->IsMenuOpen(RE::FaderMenu::MENU_NAME) &&
               !ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME) &&
               !ui->IsMenuOpen(RE::LockpickingMenu::MENU_NAME) &&
               !ui->IsMenuOpen(RE::BookMenu::MENU_NAME) &&
               !AnyCursorMenuOpen(ui);
    }

    static void UpdateAutoFontSize(float maxWidgetSize, float deltaTime)
    {
        static float s_lastSeenSize = 0.0f;
        static float s_stableTime = 0.0f;

        if (maxWidgetSize <= 0.0f)
            return;

        maxWidgetSize = std::clamp(maxWidgetSize, 8.0f, 64.0f);

        if (std::fabs(maxWidgetSize - s_lastSeenSize) > 0.5f)
        {
            s_lastSeenSize = maxWidgetSize;
            s_stableTime = 0.0f;
            return;
        }

        constexpr float debounceSeconds = 0.3f;
        s_stableTime += deltaTime;
        if (s_stableTime >= debounceSeconds)
        {
            D3DRenderer::SetTextFontSize(maxWidgetSize);
        }
    }

    static void RenderWidgets(float deltaTime)
    {
        if (!generalConfig.isHudVisible() || !ShouldDisplay())
            return;

        FlatRegenCache::tick(deltaTime);
        for (auto *widget : widgets)
            widget->updateAndRender(deltaTime);
    }

    static void RenderHUD()
    {
        const float deltaTime = D3DRenderer::GetDeltaTime();

        WidgetLayout::recomposeIfDirty();

        float maxWidgetSize = 0.0f;
        for (const auto *widget : widgets)
            maxWidgetSize = std::max(maxWidgetSize, widget->widgetSize());
        UpdateAutoFontSize(maxWidgetSize, deltaTime);

        RenderWidgets(deltaTime);

        for (auto *widget : widgets)
            widget->renderConfigOverlay();
        WidgetLayout::renderOverlay();
    }

    bool LoadConfig()
    {
        WidgetLayout::setWidgets(widgets);

        if (!std::filesystem::exists(configFile))
        {
            SKSE::log::info("No config file {} found", configFile);
            std::ofstream{configFile}.close();
            return false;
        }
        try
        {
            SKSE::log::info("Found config file {}, parsing it now", configFile);
            auto parsed = toml::parse_file(configFile);
            if (parsed.empty())
            {
                SKSE::log::info("Config file {} is empty, nothing to load", configFile);
                return false;
            }
            config = std::move(parsed);
        }
        catch (const std::exception &e)
        {
            SKSE::log::error("LoadConfig: failed to parse '{}': {}", configFile, e.what());
            return false;
        }
        SKSE::log::info("Parse done, now changing the configuration");
        generalConfig.configure(config);
        for (auto *widget : widgets)
        {
            widget->configure(config);
        }
        for (auto *widget : widgets)
        {
            auto *icon = widget->partner();
            if (!icon || widget->isIcon())
                continue;
            (widget->isEnabled() || !icon->isEnabled() ? widget : icon)->shareWithPartner();
        }
        WidgetLayout::configure(config);
        return true;
    }

    void OnDataLoaded()
    {
        SKSE::log::info("SKSEMenuFramework installed: {}", SKSEMenuFramework::IsInstalled());

        D3DRenderer::SetRenderCallback(RenderHUD);
        D3DRenderer::Install();

        RE::BSInputDeviceManager::GetSingleton()->AddEventSink(generalConfig.inputSink());

        SKSEMenuFramework::SetSection(Plugin::Name);
        SKSEMenuFramework::AddSectionItem("HUD", renderHudPage);
        SKSEMenuFramework::AddSectionItem("General", renderGeneralPage);
        SKSEMenuFramework::AddSectionItem("About", renderAbout);
    }

}
