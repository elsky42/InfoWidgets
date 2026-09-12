#pragma once

#include <cassert>
#include <concepts>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

// Vendored consumer-side header for MaybeAsrak's Perk Entry Point Extender
// (https://github.com/MaybeAsrak/MagicUtils), used to read the same
// kModSpellCost/"SpellCosts" channel adjustments that mods like aTweaks
// apply to blood-magic (health/stamina) spell costs, so widgets can display
// the cost the player will actually pay rather than the raw effect
// magnitude. Soft dependency: resolves to InvalidAPI if the DLL isn't
// loaded, so this is safe to call whether or not the mod is installed.
//
// Requires <Windows.h> (via PCH.h) to already be included by the time this
// header is -- include this AFTER "PCH.h" / any header that pulls it in,
// same as SKSEMenuFramework.h.

namespace RE
{
    using PerkEntryPoint = BGSPerkEntry::EntryPoint;
}

namespace PEPE
{
    enum struct RequestResult
    {
        Success = -1,   // Success entry point usage.
        InvalidAPI,     // API failure, interface is not detected.
        Unsupported,    // entry point is not/no longer supported.
        UnmatchedArgs,  // entry arg number doesn't match no. args given
        BadFormArg,     // Invalid forms given as args
        BadEntryPoint,  // Invalid entry point value
        BadString,      // Invalid entry point name
        NoActor,        // No perk owner
        InvalidActor,   // Perk entry invalid on target
        InvalidOut,     // Doesn't have an out when it should
    };
}

template <class T>
struct ABIContainer
{
    using pointer = T *;

    T *_data = nullptr;
    std::uint64_t _size{};

    T &operator[](std::uint64_t index) const
    {
        assert(index < _size);
        return _data[index];
    }

    uint64_t size() const { return _size; }
    ABIContainer() = default;
    ABIContainer(T *d, uint64_t s) : _data{d}, _size{s} {}
    ABIContainer(std::vector<T> &v) : _data{v.data()}, _size{v.size()} {}

    operator std::vector<T>() { return _data && _size ? std::vector<T>(_data, _data + _size) : std::vector<T>{}; }
};

namespace PerkEntryPointExtenderAPI
{
    using namespace PEPE;

    enum Version
    {
        Version1,

        Current = Version1
    };

    struct InterfaceVersion1
    {
        inline static constexpr auto VERSION = Version::Version1;

        virtual ~InterfaceVersion1() = default;

        virtual Version GetVersion() = 0;

        virtual RequestResult ApplyPerkEntryPoint(RE::Actor *target, RE::PerkEntryPoint a_entryPoint, ABIContainer<RE::TESForm *> args, void *out,
                                                   const char *category, uint8_t channel) = 0;
    };

    using CurrentInterface = InterfaceVersion1;

    inline CurrentInterface *Interface = nullptr;

    // Accesses the Perk Entry Point Extender interface, safe to call PostLoad.
    inline void *RequestInterface(Version version)
    {
        typedef void *(__stdcall * RequestFunction)(Version);

        static RequestFunction request_interface = nullptr;

        HINSTANCE API = GetModuleHandle(L"PerkEntryPointExtender.dll");
        if (API == nullptr)
            return nullptr;

        request_interface = (RequestFunction)GetProcAddress(API, "PEPE_RequestInterfaceImpl");
        if (!request_interface)
            return nullptr;

        return (CurrentInterface *)request_interface(version);
    }

    template <class InterfaceClass = CurrentInterface>
    inline InterfaceClass *RequestInterface()
    {
        static InterfaceClass *intfc = nullptr;

        if (!intfc)
        {
            intfc = reinterpret_cast<InterfaceClass *>(RequestInterface(InterfaceClass::VERSION));
            if constexpr (std::is_same_v<InterfaceClass, CurrentInterface>)
                Interface = intfc;
        }

        return intfc;
    }
}

namespace RE
{
    inline static PEPE::RequestResult HandleEntryPoint(RE::PerkEntryPoint a_entryPoint, RE::Actor *a_perkOwner,
                                                         void *out, std::string &category, uint8_t channel, std::vector<RE::TESForm *> arg_list)
    {
        auto *intfc = PerkEntryPointExtenderAPI::RequestInterface();
        if (!intfc)
            return PEPE::RequestResult::InvalidAPI;

        return intfc->ApplyPerkEntryPoint(a_perkOwner, a_entryPoint, arg_list, out, category.c_str(), channel);
    }

    inline static PEPE::RequestResult HandleEntryPoint(RE::PerkEntryPoint a_entryPoint, RE::Actor *a_perkOwner,
                                                         void *out, std::string &&category, uint8_t channel, std::vector<RE::TESForm *> arg_list)
    {
        return HandleEntryPoint(a_entryPoint, a_perkOwner, out, category, channel, arg_list);
    }

    template <class O, std::derived_from<RE::TESForm>... Args>
    inline static PEPE::RequestResult HandleEntryPoint(RE::PerkEntryPoint a_entryPoint, RE::Actor *a_perkOwner, O &out, std::string &category, uint8_t channel, Args *...a_args)
    {
        constexpr bool no_out = std::is_same_v<std::nullopt_t, O>;

        void *o = nullptr;
        if constexpr (!no_out)
        {
            if constexpr (std::is_pointer_v<O>)
                o = const_cast<std::remove_const_t<O>>(out);
            else
                o = const_cast<std::remove_const_t<O> *>(std::addressof(out));
        }

        return HandleEntryPoint(a_entryPoint, a_perkOwner, o, category, channel, {a_args...});
    }
}
