# Zapada

Un DAW simple para tocar enseguida: abrís la app, enchufás tus teclados MIDI y cada uno suena con su propio instrumento. Más completo que GarageBand, más simple que FL Studio.

- **Varios teclados a la vez**, cada uno con su instrumento, asignados solos al conectarlos y recordados para siempre.
- **128 instrumentos General MIDI y 10 baterías** incluidos (GeneralUser GS), más cualquier banco `.sf2` que quieras sumar.
- **Grabación de micrófono y guitarra** con la Behringer UMC22 (o cualquier interfaz de audio), en la línea de tiempo o directo en las celdas del modo Loop.
- **Modo Loop**: grilla de escenas para armar un tema en minutos, grabando loops con el teclado o con el micrófono.
- **Modo Pro**: pistas, línea de tiempo, piano roll, mezclador, **cadena de efectos libre** y **curvas de automatización**, y exportación a WAV.

## Instalar en macOS Catalina (10.15, Intel)

1. Bajá `Zapada-catalina.dmg` de la sección **Releases**.
2. Arrastrá Zapada a Aplicaciones.
3. La primera vez, abrila con **clic derecho → Abrir** (la app no está notarizada por Apple).
4. Aceptá el permiso de micrófono.

## Cómo se usa

### Teclados
Enchufá un teclado y aparece su tarjeta arriba. Un clic en el nombre del instrumento abre el selector (con categorías y buscador): cada clic cambia el sonido al instante, así lo escuchás tocando. El menú `···` de la tarjeta permite cambiar la batería de los pads, elegir en qué pista toca y graba el teclado, o armar una pista nueva con otro instrumento.

**Akai MPK mini mk3** (y parecidos):

| Control | Qué hace |
|---|---|
| Teclas (canal 1) | Tocan el instrumento del teclado |
| Pads en modo notas (canal 10) | Tocan una batería, en su propia pista |
| Pads en PROG CHANGE (0 a 15) | Eligen uno de 16 instrumentos favoritos (se editan desde el menú `···`) |
| Perillas K1 a K4 (CC 70 a 73) | Volumen, paneo, reverb y eco de la pista |

### Modo Loop
- Cada fila es una pista y cada columna una escena. Tocá una celda vacía para **grabar un loop**: arranca en el próximo compás, graba 1, 2, 4 u 8 compases y queda sonando en bucle.
- Tocá una celda con loop para lanzarlo o pararlo (siempre al comienzo del compás). Tocá **Escena N** para lanzar toda la columna.
- En las filas de audio (micrófono o guitarra), «Grabar audio acá» graba un compás exacto sin cortar lo que está sonando.
- Clic derecho en una celda: ritmo con pasos (para baterías), importar un loop de audio, copiar a otra escena, borrar.
- **Pasar a canción** copia las escenas a la línea de tiempo del modo Pro.

### Modo Pro
- Línea de tiempo: mover, alargar, dividir (`S`), duplicar y borrar clips; arrastrar archivos de audio; zona de bucle arrastrando en la regla.
- Piano roll: doble clic en un clip MIDI. Agregar, mover, alargar y borrar notas; fuerza de cada nota.
- Mezclador: volumen, paneo, silenciar y solo, envíos de reverb y eco, medidores y limitador en el master.
- **Pestaña Efectos**: la cadena de efectos de cada pista (y del master), con los efectos que quieras en el orden que quieras. «+» agrega un efecto en ese lugar y «<» «>» los mueven. Hay reverb, eco, chorus, compresor, ecualizador, phaser, filtro, cambio de tono, distorsión, trémolo y lo-fi.
- **Automatización**: el botón «Auto» de cada pista abre un carril donde dibujás una curva para el volumen, el paneo, los envíos o cualquier parámetro de cualquier efecto. Clic agrega un punto, arrastrar lo mueve, clic derecho lo borra o curva el tramo.
- Grabar (`R`): lo que tocás va a las pistas armadas; las pistas de audio graban la entrada 1 (micrófono) o la 2 (guitarra).
- Proyecto ▸ Exportar a WAV (24 bits).

### Atajos
`Espacio` reproducir/pausar · `R` grabar · `Cmd/Ctrl+S` guardar · `Cmd/Ctrl+Z` deshacer · `S` dividir clip · `Supr` borrar.

Los proyectos se guardan solos en `~/Music/Zapada/`.

### Más sonidos
Copiá bancos SoundFont (`.sf2`) gratuitos a `~/Library/Application Support/Zapada/library/` (en Windows, `%APPDATA%\Zapada\library`) y apretá «Buscar de nuevo» en Ajustes ▸ Sonidos. Aparecen en el selector bajo «Banco: nombre».

## Compilar

Hace falta CMake 3.22+, Ninja y un compilador de C++20 (Xcode 16.4 en Mac, Visual Studio 2022 en Windows).

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

En macOS el destino queda fijo en 10.15 y solo x86_64. La compilación en GitHub Actions lo verifica con `otool`.
En Windows conviene compilar en una ruta corta (`build-win.ps1` usa `C:\zb`).

`ZapadaUiShots` (se compila aparte con `--target ZapadaUiShots`) saca capturas de las pantallas con datos de ejemplo.

## Licencias

Zapada se publica bajo **GPLv3**, porque usa:

- [Tracktion Engine](https://github.com/Tracktion/tracktion_engine) (GPLv3)
- [JUCE](https://github.com/juce-framework/JUCE) (AGPLv3)
- [TinySoundFont](https://github.com/schellingb/TinySoundFont) (MIT)
- [sfizz](https://github.com/sfztools/sfizz) (BSD-2-Clause)

Los instrumentos vienen de [GeneralUser GS](https://www.schristiancollins.com/generaluser), de S. Christian Collins (uso libre, ver `resources/GeneralUser-GS-LICENSE.txt`). La app muestra los créditos en Ajustes.
