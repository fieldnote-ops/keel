#pragma once

// Fast pre-GUI CLI dispatcher. Returns >= 0 exit code if argv handled without GUI,
// or -1 if the GUI workbench should be launched (optionally setting initialPage / initialQuery).
struct GuiLaunchOptions {
    int initialPage = 0; // 0..5 corresponding to workspaces 1..6
    char initialQuery[256] = {0};
};

int tryRunFastCli(int argc, char *argv[], GuiLaunchOptions &guiOpts);
