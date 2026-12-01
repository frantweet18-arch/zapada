#pragma once

// Nombres en castellano de los 128 instrumentos General MIDI, en grupos de 8,
// y de las baterías del banco (bank 128).
namespace zapada::gm
{
inline constexpr const char* categories[16] =
{
    "Pianos", "Percusión suave", "Órganos", "Guitarras", "Bajos", "Cuerdas", "Orquesta", "Voces y metales",
    "Cañas", "Flautas", "Sintes solistas", "Pads", "Efectos sintéticos", "Étnicos", "Percusión", "Efectos de sonido"
};

inline constexpr const char* programs[128] =
{
    // Pianos
    "Piano de cola", "Piano brillante", "Piano eléctrico de cola", "Piano de bar", "Piano eléctrico 1", "Piano eléctrico 2", "Clavicémbalo", "Clavinet",
    // Percusión suave
    "Celesta", "Glockenspiel", "Caja de música", "Vibráfono", "Marimba", "Xilófono", "Campanas tubulares", "Dulcémele",
    // Órganos
    "Órgano de barras", "Órgano percusivo", "Órgano de rock", "Órgano de iglesia", "Armonio", "Acordeón", "Armónica", "Bandoneón",
    // Guitarras
    "Guitarra criolla", "Guitarra de acero", "Guitarra de jazz", "Guitarra limpia", "Guitarra apagada", "Guitarra saturada", "Guitarra distorsionada", "Armónicos de guitarra",
    // Bajos
    "Bajo acústico", "Bajo eléctrico (dedos)", "Bajo eléctrico (púa)", "Bajo sin trastes", "Bajo slap 1", "Bajo slap 2", "Bajo sinte 1", "Bajo sinte 2",
    // Cuerdas
    "Violín", "Viola", "Violonchelo", "Contrabajo", "Cuerdas con trémolo", "Cuerdas pizzicato", "Arpa", "Timbales",
    // Orquesta
    "Cuerdas 1", "Cuerdas 2", "Cuerdas sinte 1", "Cuerdas sinte 2", "Coro «aah»", "Voces «ooh»", "Voz sintética", "Golpe de orquesta",
    // Voces y metales
    "Trompeta", "Trombón", "Tuba", "Trompeta con sordina", "Corno francés", "Sección de metales", "Metales sinte 1", "Metales sinte 2",
    // Cañas
    "Saxo soprano", "Saxo alto", "Saxo tenor", "Saxo barítono", "Oboe", "Corno inglés", "Fagot", "Clarinete",
    // Flautas
    "Flautín", "Flauta", "Flauta dulce", "Flauta de pan", "Botella soplada", "Shakuhachi", "Silbato", "Ocarina",
    // Sintes solistas
    "Lead cuadrada", "Lead diente de sierra", "Lead calíope", "Lead chiff", "Lead charango", "Lead voz", "Lead quintas", "Lead bajo + lead",
    // Pads
    "Pad new age", "Pad cálido", "Pad polisinte", "Pad coral", "Pad arco", "Pad metálico", "Pad halo", "Pad barrido",
    // Efectos sintéticos
    "Lluvia", "Banda sonora", "Cristal", "Atmósfera", "Brillante", "Duendes", "Ecos", "Ciencia ficción",
    // Étnicos
    "Sitar", "Banjo", "Shamisen", "Koto", "Kalimba", "Gaita", "Violín popular", "Shehnai",
    // Percusión
    "Campanilla", "Agogó", "Tambores de acero", "Bloque de madera", "Taiko", "Tom melódico", "Tambor sinte", "Platillo invertido",
    // Efectos de sonido
    "Traste de guitarra", "Respiración", "Playa", "Pájaros", "Teléfono", "Helicóptero", "Aplausos", "Disparo"
};

struct DrumKit { int program; const char* name; };

inline constexpr DrumKit drumKits[] =
{
    { 0,  "Batería estándar" },
    { 8,  "Batería de sala" },
    { 16, "Batería potente (rock)" },
    { 24, "Batería electrónica" },
    { 25, "Cajas 808 / 909" },
    { 26, "Batería dance" },
    { 32, "Batería de jazz" },
    { 40, "Batería con escobillas" },
    { 48, "Percusión de orquesta" },
    { 56, "Efectos de percusión" },
};
} // namespace zapada::gm
