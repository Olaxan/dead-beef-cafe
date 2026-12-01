#pragma once

#include "datasource.h"

#include <mio/mmap.hpp>

#include <memory>
#include <filesystem>
#include <expected>
#include <system_error>

namespace fs = std::filesystem;

struct AssetData;

class DatasourceFlatbuf : public IDatasource<std::u8string_view>
{
public:

	static std::expected<std::shared_ptr<DatasourceFlatbuf>, std::error_code> open(fs::path path);

	std::string get_name() const override;

	std::optional<std::u8string_view> get(SourceIdx idx) const override;
	
protected:
	
	DatasourceFlatbuf() = delete;
	DatasourceFlatbuf(mio::mmap_source&& source);
	
	~DatasourceFlatbuf() = default;

protected:

	mio::mmap_source view_;
	const AssetData* data_;

};