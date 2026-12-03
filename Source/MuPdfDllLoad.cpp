/*
  MuPdfDllLoad.cpp

  VST3 宿主（DAW）用普通的 LoadLibrary 加载插件时，不会把插件自身目录加入
  依赖 DLL 的搜索路径，因此直接静态导入 mupdfcpp64.dll 会导致加载失败
  （ERROR_MOD_NOT_FOUND）。

  这里改为“延迟加载”（/DELAYLOAD:mupdfcpp64.dll）：首次调用 MuPDF 接口时才
  去解析 DLL，并通过下面的 failure hook 从插件自身目录显式加载，从而不依赖
  宿主的搜索路径。
*/

#if defined(_WIN32)

#include <windows.h>
#include <delayimp.h>

#include <cwchar>
#include <cstring>

namespace
{
    FARPROC WINAPI loadMuPdfFromPluginDir (unsigned dliNotify, PDelayLoadInfo pdli)
    {
        if (dliNotify != dliFailLoadLib || pdli == nullptr || pdli->szDll == nullptr)
            return nullptr;

        // 只处理 mupdfcpp64.dll 的加载失败。
        if (_stricmp (pdli->szDll, "mupdfcpp64.dll") != 0)
            return nullptr;

        // 定位本模块（插件 DLL）自身的完整路径。
        wchar_t path[MAX_PATH] = {};
        HMODULE self = nullptr;
        if (!GetModuleHandleExW (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS
                                 | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                 reinterpret_cast<LPCWSTR> (&loadMuPdfFromPluginDir),
                                 &self))
            return nullptr;

        const DWORD len = GetModuleFileNameW (self, path, MAX_PATH);
        if (len == 0 || len >= MAX_PATH)
            return nullptr;

        // 去掉文件名，得到插件所在目录，再拼上 DLL 名。
        wchar_t* slash = wcsrchr (path, L'\\');
        if (slash == nullptr)
            return nullptr;

        slash[1] = L'\0';
        wcscat_s (path, MAX_PATH, L"mupdfcpp64.dll");

        return reinterpret_cast<FARPROC> (LoadLibraryW (path));
    }
}

extern "C" const PfnDliHook __pfnDliFailureHook2 = loadMuPdfFromPluginDir;

#endif // _WIN32
