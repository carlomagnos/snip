#include "canvas.h"
#include "core.h"
#include "output.h"
#include "preview.h"
#include "selector.h"
#include "settings.h"
#include "worker.h"

namespace snip {

int runCapture(HINSTANCE instance, HWND tray, UINT problemMessage) {
    // Held while the selector is open, so pressing the key again does nothing.
    const HANDLE selecting = CreateMutexW(nullptr, FALSE, L"Local\\snip.selecting");
    if (!selecting || WaitForSingleObject(selecting, 0) == WAIT_TIMEOUT) return 0;

    const auto report = [&](CaptureProblem problem) {
        PostMessageW(tray, problemMessage, static_cast<WPARAM>(problem), 0);
        return 1;
    };

    closePreview();
    const RECT screen = virtualScreen();
    const POINT origin{screen.left, screen.top};
    const Canvas shot({width(screen), height(screen)});
    if (!shot || !copyScreen(shot, origin)) return report(CaptureProblem::screen);
    const auto section = selectSection(instance, shot, origin);
    ReleaseMutex(selecting);
    if (!section) return 0;

    const Picture picture = cutOut(shot, *section);
    const Settings settings = loadSettings();
    const bool copied = copyToClipboard(picture);
    const auto saved = folderIsReady(settings.folder) ? savePng(settings.folder, picture) : std::nullopt;
    if (!copied && !saved) return report(CaptureProblem::lost);
    if (!saved) return report(CaptureProblem::notSaved);
    if (!copied) return report(CaptureProblem::notCopied);
    if (settings.showPreviews) showPreview(instance, shot, origin, *section, *saved);
    return 0;
}

}
