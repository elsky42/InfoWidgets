#pragma once

#include <stdexcept>

#include <toml++/impl/preprocessor.hpp>

namespace InfoWidgets
{
    [[noreturn]] inline void rejectToml() { throw std::runtime_error("malformed TOML"); }
}

#undef TOML_ASSERT_ASSUME
#define TOML_ASSERT_ASSUME(expr) ((expr) ? static_cast<void>(0) : ::InfoWidgets::rejectToml())

#include <toml++/toml.hpp>
