#include "NativeExtension.h"
#include <cmath>
#include <filesystem>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace tsharp {
// ABI v1: synchronous call, borrowed UTF-8 string and numeric buffer.
using Entry = int (*)(const char*, const double*, size_t);

Value call_extension(const std::vector<Value>& a) {
	if (a.size() != 4 || !a[0].is_string() || !a[1].is_string() || !a[2].is_string() || !a[3].is_array()) {
		throw RuntimeError("native_call expects library, symbol, text, numeric array");
	}

	auto path = std::filesystem::absolute(a[0].as_string());
	auto symbol = a[1].as_string();
	auto payload = a[2].as_string();

	if (symbol.rfind("tsharp_ext_v1_", 0) != 0) {
		throw RuntimeError("Invalid extension symbol prefix");
	}

	std::vector<double> data;
	for (const auto& v : a[3].as_array()->elements) {
		if (!v.is_number()) {
			throw RuntimeError("Extension buffer must be numeric");
		}
		data.push_back(v.as_double());
	}

#ifdef _WIN32
	auto h = LoadLibraryW(path.c_str());
	if (!h) {
		throw RuntimeError("Cannot load native extension: " + path.string());
	}
	struct Guard {
		HMODULE h;
		~Guard() {
			FreeLibrary(h);
		}
	} guard{h};
	auto entry = reinterpret_cast<Entry>(GetProcAddress(h, symbol.c_str()));
#else
	auto h = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
	if (!h) {
		throw RuntimeError(std::string("Cannot load native extension: ") + dlerror());
	}

	struct Guard {
		void* h;
		~Guard() {
			dlclose(h);
		}
	} guard{h};
	auto entry = reinterpret_cast<Entry>(dlsym(h, symbol.c_str()));

#endif
	if (!entry) {
		throw RuntimeError("Extension entry not found: " + symbol);
	}
	
	return Value(entry(payload.c_str(), data.data(), data.size()));
}
}
