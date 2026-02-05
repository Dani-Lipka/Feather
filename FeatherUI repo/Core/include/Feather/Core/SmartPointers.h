#pragma once

#include <memory>
#include <concepts>
#include <type_traits>

namespace Feather::Core
{
	// Modern C++20 aliases
	template<typename T>
	using Unique = std::unique_ptr<T>;

	template<typename T>
	using Shared = std::shared_ptr<T>;

	template<typename T>
	using Weak = std::weak_ptr<T>;

	// C++20 concept for constructible types
	template<typename T, typename... Args>
	concept Constructible = std::constructible_from<T, Args...>;

	// Factory functions with C++20 concepts
	template<typename T, typename... Args>
		requires Constructible<T, Args...>
	[[nodiscard]] constexpr Unique<T> MakeUnique(Args&&... args)
	{
		return std::make_unique<T>(std::forward<Args>(args)...);
	}

	template<typename T, typename... Args>
		requires Constructible<T, Args...>
	[[nodiscard]] constexpr Shared<T> MakeShared(Args&&... args)
	{
		return std::make_shared<T>(std::forward<Args>(args)...);
	}

	// C++20 concept for smart pointer types
	template<typename T>
	concept SmartPointer = requires(T t)
	{
		typename T::element_type;
		{ t.get() } -> std::convertible_to<typename T::element_type*>;
		{ t.reset() } -> std::same_as<void>;
	};

	// Concept for weak pointer
	template<typename T>
	concept WeakPointer = SmartPointer<T> && requires(T t)
	{
		{ t.lock() } -> std::convertible_to<Shared<typename T::element_type>>;
		{ t.expired() } -> std::convertible_to<bool>;
	};
}
