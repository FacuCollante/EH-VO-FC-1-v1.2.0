# EH VO FC-1 v1.2.0

Plugin VST3 (JUCE 8 + CMake) que replica el sonido del Boss CH-1 Super Chorus.
La interfaz es la foto del pedal sobre piso de madera: las 4 perillas giran, el pedal de pie activa/desactiva
el efecto (el LED CHECK se apaga) y el panel negro de abajo a la izquierda es el gestor de presets.

## Compilar
Subir esta carpeta a GitHub: el workflow `.github/workflows/build.yml` compila en Windows
y deja el VST3 como artefacto (`EHVO-FC1-VST3-Windows`).

## Presets
Archivos `.ehvo` en `%APPDATA%\EH VO\FC-1\Presets` (Windows) o `~/Library/EH VO/FC-1/Presets` (macOS).
`<` `>` cambian de preset, SAVE guarda con nombre, LOAD abre la lista y "Cargar desde archivo...".

## Ajustar el sonido
Todo lo estimado esta en `Source/ChorusDSP.h`, namespace `fc1::tuning`
(retardo central, barrido, rango de RATE, corte de los filtros, rango del EQ, nivel del efecto).

## Ajustar la interfaz
Posiciones de perillas, LED, pedal y barra de presets: namespace `layout` en `Source/PluginEditor.h`.
