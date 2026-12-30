# Smart Railway Crossing

Extract the ZIP. In VS Code, choose **File → Open Folder** and open the
extracted **SmartRailwayCrossing** folder. Keep `audio/` beside `main.cpp`.
Use **Terminal → New Terminal** in VS Code for the build and run commands.

## macOS

If you need Apple's Command Line Tools, run this once and finish the
installer. [Apple setup guide](https://developer.apple.com/documentation/xcode/installing-the-command-line-tools/)

```bash
xcode-select --install
```

From the project folder in VS Code, build and run.

```bash
clang++ -std=c++11 main.cpp -o crossing -framework OpenGL -framework GLUT
./crossing
```

The project uses the Mac's built-in `afplay` for audio.

## Windows

Install [MSYS2](https://www.msys2.org/) and open **MSYS2 UCRT64** from
the Start menu. Run the update. If the update closes the terminal,
reopen **MSYS2 UCRT64** and run it again.

```bash
pacman -Syu
```

Then install the compiler and FreeGLUT in that same terminal.
[GCC package](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-gcc) · [FreeGLUT package](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-freeglut)

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-freeglut
```

In the VS Code **PowerShell** terminal for the project folder, run the
commands below. If MSYS2 is installed elsewhere, substitute its actual
`ucrt64\bin` path. The first line makes GCC and the FreeGLUT DLL
available in this terminal.

```powershell
$env:Path = "C:\msys64\ucrt64\bin;$env:Path"
g++ -std=c++11 main.cpp -o crossing.exe -lfreeglut -lopengl32 -lglu32 -lwinmm
.\crossing.exe
```
