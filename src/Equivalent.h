// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 dsy0007
//
// Equivalent.h - 두 TOML 문서의 의미(값 트리) 동등성 비교
// 포맷 결과 검증용: 키/값/타입/중첩 구조가 완전히 같아야 true
// (toml++ 의 operator== 는 NaN != NaN 이므로 직접 구현)
#pragma once
#include <cmath>
#include "toml.hpp"

namespace tomllint
{
	inline bool equivalent(const toml::node& a, const toml::node& b)
	{
		if (a.type() != b.type()) return false;

		switch (a.type())
		{
		case toml::node_type::table:
		{
			const toml::table& ta = *a.as_table();
			const toml::table& tb = *b.as_table();
			if (ta.size() != tb.size() || ta.is_inline() != tb.is_inline()) return false;
			for (auto&& [k, v] : ta)
			{
				const toml::node* o = tb.get(k.str());
				if (!o || !equivalent(v, *o)) return false;
			}
			return true;
		}
		case toml::node_type::array:
		{
			const toml::array& xa = *a.as_array();
			const toml::array& xb = *b.as_array();
			if (xa.size() != xb.size()) return false;
			for (size_t i = 0; i < xa.size(); ++i)
				if (!equivalent(xa[i], xb[i])) return false;
			return true;
		}
		case toml::node_type::floating_point:
		{
			const double x = a.as_floating_point()->get();
			const double y = b.as_floating_point()->get();
			if (std::isnan(x) || std::isnan(y)) return std::isnan(x) && std::isnan(y);
			return x == y && std::signbit(x) == std::signbit(y);
		}
		case toml::node_type::string:    return a.as_string()->get() == b.as_string()->get();
		case toml::node_type::integer:   return a.as_integer()->get() == b.as_integer()->get();
		case toml::node_type::boolean:   return a.as_boolean()->get() == b.as_boolean()->get();
		case toml::node_type::date:      return a.as_date()->get() == b.as_date()->get();
		case toml::node_type::time:      return a.as_time()->get() == b.as_time()->get();
		case toml::node_type::date_time: return a.as_date_time()->get() == b.as_date_time()->get();
		default:                         return false;
		}
	}
}
