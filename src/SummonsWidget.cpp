#include "SummonsWidget.h"

#include <chrono>
#include <format>

#include "ConfigUi.h"
#include "PerkEntryPointExtenderAPI.h"

namespace InfoWidgets
{
    namespace
    {
        using Archetype = RE::EffectArchetypes::ArchetypeID;

        constexpr std::array<const char *, kSummonTypeCount> kKeywords{
            "MagicSummonUndead", "MagicSummonDaedra", "MagicSummonSpirit", "MagicSummonSimulacrum"};

        std::optional<std::size_t> typeOf(const RE::EffectSetting *effect)
        {
            if (!effect)
                return std::nullopt;
            if (effect->HasArchetype(Archetype::kReanimate))
                return static_cast<std::size_t>(SummonType::Undead);
            if (!effect->HasArchetype(Archetype::kSummonCreature))
                return std::nullopt;
            for (std::size_t i = 0; i < kKeywords.size(); ++i)
                if (effect->HasKeywordString(kKeywords[i]))
                    return i;
            return std::nullopt;
        }

        struct SpellChoices
        {
            std::array<RE::MagicItem *, kSummonTypeCount> spells{};
            bool raisesDead{false};

            void consider(RE::MagicItem *spell)
            {
                if (!spell)
                    return;
                for (const auto *effect : spell->effects)
                {
                    if (!effect)
                        continue;
                    const auto type = typeOf(effect->baseEffect);
                    if (!type)
                        continue;
                    const bool raises = effect->baseEffect->HasArchetype(Archetype::kReanimate);
                    const bool better = raises && !raisesDead;
                    if (spells[*type] && !better)
                        continue;
                    spells[*type] = spell;
                    raisesDead |= better;
                }
            }
        };

        const SpellChoices &anySpells()
        {
            static const SpellChoices choices = [] {
                SpellChoices found;
                if (auto *data = RE::TESDataHandler::GetSingleton())
                    for (auto *spell : data->GetFormArray<RE::SpellItem>())
                        if (spell && spell->GetSpellType() == RE::MagicSystem::SpellType::kSpell)
                            found.consider(spell);
                return found;
            }();
            return choices;
        }

        SpellChoices knownSpells(RE::PlayerCharacter *player)
        {
            SpellChoices found;
            for (auto *spell : player->GetActorRuntimeData().addedSpells)
                found.consider(spell);
            if (auto *base = player->GetActorBase(); base && base->actorEffects)
                for (std::uint32_t i = 0; i < base->actorEffects->numSpells; ++i)
                    found.consider(base->actorEffects->spells[i]);
            return found;
        }

        std::optional<SummonSlots> readSlots()
        {
            auto *player = RE::PlayerCharacter::GetSingleton();
            auto *process = player ? player->GetActorRuntimeData().currentProcess : nullptr;
            if (!process || !process->middleHigh)
                return std::nullopt;

            SummonSlots slots;
            auto spells = knownSpells(player);
            for (const auto &commanded : process->middleHigh->commandedActors)
            {
                const auto *active = commanded.activeEffect;
                if (!active || !active->effect || !active->effect->baseEffect ||
                    active->flags.any(RE::ActiveEffect::Flag::kDispelled))
                    continue;
                const auto *effect = active->effect->baseEffect;
                if (effect->HasKeywordString("MagicSpecialConjuration"))
                    continue;
                if (const auto type = typeOf(effect))
                {
                    ++slots.pools[*type].active;
                    if (!spells.spells[*type])
                        spells.spells[*type] = active->spell;
                }
                else
                    ++slots.untyped;
            }

            for (std::size_t i = 0; i < kSummonTypeCount; ++i)
            {
                auto *spell = spells.spells[i] ? spells.spells[i] : anySpells().spells[i];
                if (!spell)
                    continue;
                float limit = 1.0f;
                float capped = 0.0f;
                auto &pool = slots.pools[i];
                RE::BGSEntryPoint::HandleEntryPoint(RE::PerkEntryPoint::kModCommandedActorLimit, player, spell, &limit);
                RE::HandleEntryPoint(RE::PerkEntryPoint::kModSpellCost, player, &capped, "VanillaCapped", 3, {spell});
                RE::HandleEntryPoint(RE::PerkEntryPoint::kModSpellCost, player, &pool.reserved, kKeywords[i], 3, {spell});
                pool.general = SummonSlots::generalLimit(limit, capped);
            }
            return slots;
        }

        const std::optional<SummonSlots> &currentSlots()
        {
            using Clock = std::chrono::steady_clock;
            static std::optional<SummonSlots> slots;
            static std::optional<Clock::time_point> readAt;
            const auto now = Clock::now();
            if (!readAt || now - *readAt >= std::chrono::milliseconds(200))
            {
                slots = readSlots();
                readAt = now;
            }
            return slots;
        }
    }

    std::optional<std::string> SummonsMixin::summonsText() const
    {
        const auto &slots = currentSlots();
        if (!slots)
            return std::nullopt;
        const int active = _type ? slots->active(*_type) : slots->totalActive();
        const int limit = _type ? slots->limit(*_type) : slots->totalLimit();
        if ((_hideWhenZero && active == 0) || (!_type && _hideWhenOneType && slots->onlyOneTypeActive()))
            return std::nullopt;
        return std::format("{} / {}", active, limit);
    }

    void SummonsMixin::loadSettings(const toml::table &root, const std::string &section)
    {
        _hideWhenZero = root.at_path(section + ".hideWhenZero").value_or(_hideWhenZero);
        if (!_type)
            _hideWhenOneType = root.at_path(section + ".hideWhenOneType").value_or(_hideWhenOneType);
    }

    void SummonsMixin::saveSettings(toml::table &root, const std::string &section)
    {
        auto &sec = *root.get_as<toml::table>(section);
        sec.insert_or_assign("hideWhenZero", _hideWhenZero);
        if (!_type)
            sec.insert_or_assign("hideWhenOneType", _hideWhenOneType);
    }

    bool SummonsMixin::renderSettings()
    {
        bool changed = ConfigUi::checkbox("Hide when none are active", &_hideWhenZero);
        if (!_type)
            changed |= ConfigUi::checkbox("Hide when all are the same type", &_hideWhenOneType);
        return changed;
    }

    void SummonsTextWidget::update() { _text = summonsText().value_or(""); }

    SummonsIconWidget::SummonsIconWidget(std::string name, std::optional<SummonType> type, const char *icon)
        : SummonsWidget(std::move(name), type)
    {
        _icon = _defaultIcon = icon;
    }

    void SummonsIconWidget::update() { _text = summonsText() ? _icon : ""; }
}
