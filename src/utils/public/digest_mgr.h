#pragma once

#include <unordered_map>
#include <string>

template<typename InT, typename ValT>
class DigestManager
{
public:

	DigestManager() = default;
	~DigestManager() = default;

	std::size_t add(InT key, ValT val)
	{
		std::size_t hash = std::hash<InT>()(key);
		lookup_[hash] = val;
		return hash;
	}

	std::optional<ValT> find(InT key) const
	{
		std::size_t hash = std::hash<InT>()(key);
		if (auto it = lookup_.find(hash); it != lookup_.end())
		{
			return it->second;
		}
		return std::nullopt;
	}

protected:

	std::unordered_map<std::size_t, ValT> lookup_;
};