#ifndef NATIVEUTILS_H
#define NATIVEUTILS_H

#include <string>

/**
 * Native Windows utility functions
 * Uses IFileOpenDialog for native folder picker instead of Qt's QFileDialog
 * USES STD::WSTRING TO AVOID QT DEPENDENCIES (and include path conflicts)
 */
class NativeUtils {
public:
  /**
   * Opens the native Windows folder picker dialog
   * @param title Dialog title
   * @param initialDir Initial directory to open (optional)
   * @param parentHWnd Parent window handle (optional, pass nullptr for no
   * parent)
   * @return Selected folder path, or empty string if cancelled
   */
  static std::wstring
  selectFolder(const std::wstring &title,
               const std::wstring &initialDir = std::wstring(),
               void *parentHwnd = nullptr);
};

#endif // NATIVEUTILS_H
