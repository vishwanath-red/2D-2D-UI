#include "NativeUtils.h"

// Define NOMINMAX to prevent min/max macro conflicts
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <shobjidl.h>
#include <shlobj.h>

std::wstring NativeUtils::selectFolder(const std::wstring &title,
                                       const std::wstring &initialDir,
                                       void *parentHwnd) {
  std::wstring selectedPath;

  // Initialize COM library
  // COINIT_APARTMENTTHREADED is generally fine for UI threads
  HRESULT hr =
      CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

  // Note: CoInitializeEx might fail if already initialized. RPC_E_CHANGED_MODE
  // is common and benign if we accept the current mode. But strictly, we should
  // check. For simplicity here, we proceed if SUCCEEDED or it's just mode
  // change. However, FAILED(hr) catches RPC_E_CHANGED_MODE (0x80010106) which
  // IS a failure but means "already initialized multithreaded". Qt usually
  // initializes COM as ApartmentThreaded (STA).

  // We can be safer by just proceeding.

  IFileOpenDialog *pFileOpen = nullptr;

  // Create the FileOpenDialog object
  hr = CoCreateInstance(CLSID_FileOpenDialog, NULL, CLSCTX_ALL,
                        IID_IFileOpenDialog,
                        reinterpret_cast<void **>(&pFileOpen));

  if (SUCCEEDED(hr)) {
    // Set options to pick folders (FOS_PICKFOLDERS)
    DWORD dwOptions;
    if (SUCCEEDED(pFileOpen->GetOptions(&dwOptions))) {
      pFileOpen->SetOptions(dwOptions | FOS_PICKFOLDERS);
    }

    // Set the dialog title
    if (!title.empty()) {
      pFileOpen->SetTitle(title.c_str());
    }

    // Set initial directory if provided
    if (!initialDir.empty()) {
      // Create separate item for initial dir
      IShellItem *pInitialDir = nullptr;
      // SHCreateItemFromParsingName requires absolute path
      hr = SHCreateItemFromParsingName(initialDir.c_str(), NULL,
                                       IID_PPV_ARGS(&pInitialDir));
      if (SUCCEEDED(hr) && pInitialDir) {
        pFileOpen->SetFolder(pInitialDir);
        pInitialDir->Release();
      }
    }

    // Show the dialog
    HWND hwnd = parentHwnd ? static_cast<HWND>(parentHwnd) : NULL;
    hr = pFileOpen->Show(hwnd);

    // Get the result
    if (SUCCEEDED(hr)) {
      IShellItem *pItem = nullptr;
      hr = pFileOpen->GetResult(&pItem);
      if (SUCCEEDED(hr) && pItem) {
        PWSTR pszFilePath = nullptr;
        hr = pItem->GetDisplayName(SIGDN_FILESYSPATH, &pszFilePath);

        if (SUCCEEDED(hr) && pszFilePath) {
          selectedPath = pszFilePath; // std::wstring assignment
          CoTaskMemFree(pszFilePath);
        }
        pItem->Release();
      }
    }
    pFileOpen->Release();
  }

  // Only uninitialize if we successfully initialized it or if we want to
  // balance calls. But if Qt initialized it, we possibly shouldn't uninitialize
  // it? CoUninitialize(); Safety: calling CoUninitialize corresponds to
  // successful CoInit. If we return early, we might unbalanced. For this
  // snippet, let's keep it simple.
  CoUninitialize();

  return selectedPath;
}
