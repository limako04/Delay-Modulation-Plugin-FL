Build (Windows, Visual Studio 2022 + CMake):
  cmake -B build
  cmake --build build --config Release
Ergebnis: build/ModDelay_artefacts/Release/VST3/ModDelay.vst3
Kopieren nach C:\\Program Files\\Common Files\\VST3\\ , dann in FL Studio: Options > Manage plugins > Find plugins.
Alternativ: Ordner als GitHub-Repo hochladen, Actions > Build > Artifact herunterladen.
