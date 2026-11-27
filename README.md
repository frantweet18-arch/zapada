# Zapada

Un DAW simple para tocar enseguida: abrís la app, enchufás tus teclados MIDI y cada uno suena con su propio instrumento.

- Varios teclados a la vez, cada uno con su instrumento, asignados solos al conectarlos.
- Grabación de micrófono y guitarra con la Behringer UMC22.
- Modo **Loop** (armar un tema en minutos) y modo **Pro** (pistas, mezcla y efectos).
- Biblioteca de instrumentos sampleados con licencias libres.

> Estado: **etapa 0** (prueba de humo). La app abre, detecta los teclados y les asigna un instrumento a cada uno. El resto viene por etapas.

## Instalar en macOS Catalina (10.15, Intel)

1. Bajá `Zapada-catalina.dmg` de la sección **Releases**.
2. Arrastrá Zapada a Aplicaciones.
3. La primera vez, abrila con **clic derecho → Abrir** (la app no está notarizada por Apple).
4. Aceptá el permiso de micrófono.

## Compilar

Hace falta CMake 3.22+, Ninja y un compilador de C++20 (Xcode 16.4 en Mac, Visual Studio 2022 en Windows).

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

En macOS el destino queda fijo en 10.15 y solo x86_64. La compilación en GitHub Actions lo verifica con `otool`.
En Windows conviene compilar en una ruta corta (`build-win.ps1` usa `C:\zb`).

## Instrumentos

Los instrumentos `.sfz` van en `Application Support/Zapada/library` (en Windows, `%APPDATA%\Zapada\library`).
Si todavía no hay ninguno instalado, suena el sinte interno 4OSC.

## Licencias

Zapada se publica bajo **GPLv3**, porque usa:

- [Tracktion Engine](https://github.com/Tracktion/tracktion_engine) (GPLv3)
- [JUCE](https://github.com/juce-framework/JUCE) (AGPLv3)
- [sfizz](https://github.com/sfztools/sfizz) (BSD-2-Clause)

Los instrumentos que se incluyen o se descargan tienen sus propias licencias (CC0, CC-BY, MIT…); la app mostrará los créditos.
