# Zapada

Un DAW simple para tocar enseguida: abrís la app, enchufás tus teclados MIDI y cada uno suena con su propio instrumento. Más completo que GarageBand, más simple que FL Studio.

- **Varios teclados a la vez**, cada uno con su instrumento, asignados solos al conectarlos y recordados para siempre.
- **Pianos sampleados de verdad**: piano de cola Yamaha C5 (Salamander) y piano vertical Kawai, normales y **brillantes** (el sonido de piano del rock).
- **El Yamaha DX7 original**: el motor FM de Dexed con los **256 sonidos de fábrica** (ROM1A a ROM4B): E.PIANO 1, E.GRAND (tipo CP-80), BASS 1, BRASS, STRINGS…
- **128 instrumentos General MIDI y 10 baterías** incluidos (GeneralUser GS), más cualquier banco `.sf2` o instrumento `.sfz` que quieras sumar.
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
| Perillas K1 a K4 (CC 70 a 73) | Volumen, paneo, reverb y eco de la pista. Toman el control recién cuando pasan por el valor actual: rozarlas no deja muda la pista |

Si un teclado no suena, **Ajustes ▸ Teclados y pads** muestra en vivo qué manda cada teclado, a dónde va cada mensaje (teclas, pads, perillas), si el instrumento está cargado y el volumen de las teclas, con botones para probar el sonido y para subir el volumen.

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

### Sonidos
- **Pianos**: «Piano de cola» (Yamaha C5), «Piano brillante (rock)», «Piano vertical (Kawai)» y su versión brillante, el piano eléctrico de cola tipo CP-70 y los pianos del DX7.
- **DX7**: una categoría por cartucho (DX7 ROM 1A a 4B) con los nombres originales.
- **Más sonidos**: copiá bancos SoundFont (`.sf2`) o instrumentos SFZ gratuitos a `~/Library/Application Support/Zapada/library/` (en Windows, `%APPDATA%\Zapada\library`) y apretá «Buscar de nuevo» en Ajustes ▸ Sonidos.

## Compilar

Hace falta CMake 3.22+, Ninja y un compilador de C++20 (Xcode 16.4 en Mac, Visual Studio 2022 en Windows).

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

En macOS el destino queda fijo en 10.15 y solo x86_64. La compilación en GitHub Actions lo verifica con `otool`.
En Windows conviene compilar en una ruta corta (`build-win.ps1` usa `C:\zb`).

Al configurar, CMake baja el banco GM y el paquete de sonidos (`zapada-sonidos-1.zip`, del release `sonidos-1` de este repo), los verifica por SHA-256 y los copia dentro de la app.

`ZapadaUiShots` (se compila aparte con `--target ZapadaUiShots`) saca capturas de las pantallas en tres tamaños de ventana. Ni los tests ni las capturas suenan por los parlantes: la salida de audio queda en silencio (`ZAPADA_TEST=nombre` corre un solo test).

## Licencias

Zapada se publica bajo **GPLv3**, porque usa:

- [Tracktion Engine](https://github.com/Tracktion/tracktion_engine) (GPLv3)
- [JUCE](https://github.com/juce-framework/JUCE) (AGPLv3)
- [TinySoundFont](https://github.com/schellingb/TinySoundFont) (MIT)
- [sfizz](https://github.com/sfztools/sfizz) (BSD-2-Clause)
- El motor del DX7 de [Dexed](https://github.com/asb2m10/dexed) 0.9.4 (GPLv3), sobre Music Synthesizer for Android de Google (Apache 2.0), en `third_party/dexed`
- La tipografía [Inter](https://github.com/rsms/inter) (SIL Open Font License 1.1)

Sonidos: [GeneralUser GS](https://www.schristiancollins.com/generaluser) de S. Christian Collins (uso libre, `resources/GeneralUser-GS-LICENSE.txt`); Salamander Grand Piano de Alexander Holm (CC-BY 3.0) y Upright Piano KW (CC0), de [FreePats](http://freepats.zenvoid.org); los cartuchos de fábrica del Yamaha DX7. Detalle en `resources/LICENCIAS-sonidos.txt`. La app muestra los créditos en Ajustes.
