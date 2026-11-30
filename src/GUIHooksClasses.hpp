#pragma once

#include <Windows.h>
#include "Logger.h"
#include <MinHook.h>
#include <format>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

template <typename FunctionPtrT>
class c_hook {
public:
	c_hook(std::uintptr_t target = 0)
		: _target(target)
	{
		MH_Initialize();
	}

	~c_hook()
	{
		this->remove();
	}

	c_hook(const c_hook&) = delete;
	c_hook& operator=(const c_hook&) = delete;

	c_hook(c_hook&& other) noexcept
		: _create_status(other._create_status)
		, _target(other._target)
		, _detour(other._detour)
		, _original(other._original)
		, _enabled(other._enabled)
	{
		other._target = 0;
		other._detour = nullptr;
		other._original = nullptr;
		other._enabled = false;
		other._create_status = MH_UNKNOWN;
	}

	c_hook& operator=(c_hook&& other) noexcept
	{
		if (this != &other) {
			remove();
			_create_status = other._create_status;
			_target = other._target;
			_detour = other._detour;
			_original = other._original;
			_enabled = other._enabled;

			other._target = 0;
			other._detour = nullptr;
			other._original = nullptr;
			other._enabled = false;
			other._create_status = MH_UNKNOWN;
		}
		return *this;
	}

	const char* status() const { return MH_StatusToString(_create_status); }

	bool add(FunctionPtrT detour, bool enable = true)
	{
		if (!_target) {
			ClientLog(LogLevel::Error, "c_hook::add: invalid target address (0)");
			return false;
		}
		_detour = reinterpret_cast<void*>(detour);
		_create_status = MH_CreateHook(reinterpret_cast<void*>(_target), _detour, reinterpret_cast<void**>(&_original));
		if (_create_status == MH_OK) {
			if (!enable)
				return true;
			MH_STATUS enableStatus = MH_EnableHook(reinterpret_cast<void*>(_target));
			if (enableStatus == MH_OK) {
				_enabled = true;
				ClientLog(LogLevel::Info, std::format("Hook at {:#x} created and enabled successfully via MinHook", _target));
				return true;
			} else {
				ClientLog(LogLevel::Error, std::format("Failed to enable hook at {:#x}: {}", _target, MH_StatusToString(enableStatus)));
				return false;
			}
		} else {
			ClientLog(LogLevel::Error, std::format("Failed to create hook at {:#x}: {}", _target, MH_StatusToString(_create_status)));
			return false;
		}
	}

	void set_adr(std::uintptr_t target) { _target = target; }
	std::uintptr_t get_adr() const { return _target; }

	bool enable()
	{
		if (!_target)
			return false;
		auto status = MH_EnableHook(reinterpret_cast<void*>(_target));
		_enabled = (status == MH_OK);
		return _enabled;
	}

	bool disable()
	{
		if (!_target)
			return false;
		auto status = MH_DisableHook(reinterpret_cast<void*>(_target));
		if (status == MH_OK) {
			_enabled = false;
			return true;
		}
		return false;
	}

	bool remove()
	{
		if (!_target)
			return false;
		if (_enabled) {
			disable();
		}
		auto status = MH_RemoveHook(reinterpret_cast<void*>(_target));
		if (status == MH_OK) {
			_original = nullptr;
			_detour = nullptr;
			_enabled = false;
			return true;
		}
		return false;
	}

	FunctionPtrT get_original() const { return _original; }
	bool is_enabled() const { return _enabled; }

	template <typename... Args>
	auto call_original(Args&&... args) const
	{
		using ReturnType = std::invoke_result_t<FunctionPtrT, Args...>;
		if (!_original) {
			if constexpr (!std::is_void_v<ReturnType>) {
				return ReturnType {};
			} else {
				return;
			}
		}
		if constexpr (std::is_void_v<ReturnType>) {
			(*_original)(std::forward<Args>(args)...);
		} else {
			return (*_original)(std::forward<Args>(args)...);
		}
	}

private:
	MH_STATUS _create_status { MH_UNKNOWN };
	std::uintptr_t _target { 0 };
	void* _detour { nullptr };
	FunctionPtrT _original { nullptr };
	bool _enabled { false };
};
