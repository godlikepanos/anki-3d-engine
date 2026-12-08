// Copyright (C) 2009-present, Panagiotis Christopoulos Charitos and contributors.
// All rights reserved.
// Code licensed under the BSD License.
// http://www.anki3d.org/LICENSE

#pragma once

#include <AnKi/Util/StdTypes.h>
#include <AnKi/Util/Assert.h>

namespace anki {

template<typename T>
class Optional;

namespace detail {
class NullOptional
{
};

template<typename T>
inline constexpr Bool kIsOptional = false;

template<typename T>
inline constexpr Bool kIsOptional<Optional<T>> = true;
} // end namespace detail

inline constexpr detail::NullOptional kNullOptional;

// It's like std::optional but AnKi asserts.
template<typename T>
class Optional
{
public:
	// Ctors & dtors

	Optional() = default;

	Optional(detail::NullOptional)
	{
	}

	Optional(const Optional& v)
	{
		*this = v;
	}

	Optional(Optional&& v)
	{
		*this = std::move(v);
	}

	// A trick so we can accept implicit conversions where the v is not of type T
	template<typename U = T>
	explicit(!std::is_convertible_v<U&&, T>) Optional(U&& v) requires(
		std::is_constructible_v<
			T,
			U&&> && !std::is_same_v<std::remove_cvref_t<U>, Optional> && !std::is_same_v<std::remove_cvref_t<U>, detail::NullOptional> && !(std::is_same_v<std::remove_cv_t<T>, Bool> && detail::kIsOptional<std::remove_cvref_t<U>>))
	{
		::new(&m_val) T(std::forward<U>(v));
		m_isSet = true;
	}

	~Optional()
	{
		reset();
	}

	// Common operators

	Optional& operator=(const Optional& b)
	{
		if(m_isSet && b.m_isSet)
		{
			m_val = b.m_val;
		}
		else if(b.m_isSet)
		{
			::new(&m_val) T(b.m_val);
			m_isSet = true;
		}
		else
		{
			reset();
		}

		return *this;
	}

	Optional& operator=(Optional&& b)
	{
		if(this == &b)
		{
			return *this;
		}

		if(m_isSet && b.m_isSet)
		{
			m_val = std::move(b.m_val);
		}
		else if(b.m_isSet)
		{
			::new(&m_val) T(std::move(b.m_val));
			m_isSet = true;
		}
		else
		{
			reset();
		}

		return *this;
	}

	// Same trick as the ctor, otherwise U -> T and U -> Optional are ambiguous
	template<typename U = T>
	Optional& operator=(U&& v) requires(
		std::is_constructible_v<T, U&&>&& std::is_assignable_v<
			T&, U&&> && !std::is_same_v<std::remove_cvref_t<U>, Optional> && !std::is_same_v<std::remove_cvref_t<U>, detail::NullOptional>)
	{
		if(m_isSet)
		{
			m_val = std::forward<U>(v);
		}
		else
		{
			::new(&m_val) T(std::forward<U>(v));
			m_isSet = true;
		}

		return *this;
	}

	// Other operators

	explicit operator Bool() const
	{
		return m_isSet;
	}

	T& operator*()
	{
		ANKI_ASSERT(m_isSet);
		return m_val;
	}

	const T& operator*() const
	{
		ANKI_ASSERT(m_isSet);
		return m_val;
	}

	T* operator->()
	{
		ANKI_ASSERT(m_isSet);
		return &m_val;
	}

	const T* operator->() const
	{
		ANKI_ASSERT(m_isSet);
		return &m_val;
	}

	// Other

	void reset()
	{
		if(m_isSet)
		{
			m_val.~T();
			m_isSet = false;
		}
	}

private:
	union
	{
		U8 m_char = 0;
		T m_val;
	};

	Bool m_isSet = false;
};

} // end namespace anki
