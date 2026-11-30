#pragma once

#include "datasource.h"

#include <mio/mmap.hpp>

#include <filesystem>

namespace fs = std::filesystem;

struct AssetData;

class DatasourceFlatbuf : public IDatasource<std::u8string_view>
{
public:

	DatasourceFlatbuf();

	void init_from(fs::path path);

	void open() override;
	void close() override;

	std::string get_name() const override;

	std::optional<std::u8string_view> get(SourceIdx idx) const override;

	~DatasourceFlatbuf() = default;

protected:

	mio::mmap_source view_;
	const AssetData* data_;

};