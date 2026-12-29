#pragma once

#include <concepts>
#include <memory>
#include <type_traits>

namespace haylen::lua {

// Describes how a C++ type lives in Lua as userdata. Specializations provide the metatable name and the stored representation: the value itself, a shared pointer to it, or a weak pointer to an object that something else owns, which Lua sees as released once its owner destroys it.
template <typename T> struct Type;

template <typename T>
concept Bound = requires {
    { Type<T>::kName } -> std::convertible_to<const char*>;
    typename Type<T>::Storage;
};

template <typename T>
concept SharedBound = Bound<T> && std::same_as<typename Type<T>::Storage, std::shared_ptr<T>>;

template <typename T>
concept WeakBound = Bound<T> && std::same_as<typename Type<T>::Storage, std::weak_ptr<T>>;

template <typename T>
concept ValueBound = Bound<T> && std::same_as<typename Type<T>::Storage, T>;

// A type whose storage holds something to free, such as a shared pointer or a string. Only its userdata get a finalizer, since every finalizer costs the collector a call, which a plain value, such as a vector, has no use for.
template <typename T>
concept FinalizedBound = Bound<T> && !std::is_trivially_destructible_v<typename Type<T>::Storage>;

// A type whose specialization says with `kPlain` that its values are all that they hold, such as a vector, which scripts make by the thousands in a frame. Its userdata have no user value, so each one takes a third less memory and the collector looks into none, and they keep no field.
template <typename T>
concept PlainBound = ValueBound<T> && !FinalizedBound<T> && requires { requires Type<T>::kPlain; };

} // namespace haylen::lua
