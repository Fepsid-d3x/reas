# REAS_Translator

![C](https://img.shields.io/badge/C-11-blue) [![DOCTEST](https://img.shields.io/badge/DOCTEST-v2.5.2-green)](tests/)

---

Транслятор шейдеров для C11.

REAS (RabbitEngine Auto-translation of Shaders) - это небольшой практичный транслятор из исходника в исходник. Вместо того чтобы поддерживать отдельный шейдер под каждое графическое API, вы один раз описываете шейдер в файле `.reas` - стадии `vertex` и `fragment`, написанные на GLSL с несколькими удобствами сверху - и транслируете его во время выполнения или на этапе сборки в нативный исходник шейдера для OpenGL 3.3 (GLSL 330 core), Vulkan (GLSL 450) и DirectX (HLSL 5.0)

```reas
shader Basic
{
    vertex
    {
        in vec3 aPos;
        in vec2 aUV;

        out vec2 vUV;

        uniform mat4 uMVP;

        void main()
        {
            vUV = aUV;
            position = uMVP * vec4(aPos, 1.0);
        }
    }

    fragment
    {
        in vec2 vUV;

        out vec4 color;

        uniform sampler2D uTex;

        void main()
        {
            color = texture(uTex, vUV);
        }
    }
}
```

---

## Возможности

- **Один исходник, три цели** - `REAS_TARGET_OPENGL33`, `REAS_TARGET_VULKAN`, `REAS_TARGET_HLSL`; можно транслировать под одну цель или под все сразу за один вызов
- **Стадии** - `shader Name { vertex { ... } fragment { ... } }`; неизвестные блоки стадий пропускаются
- **Алиасы** - `position = ...` превращается в `gl_Position` (или `output.position` в HLSL), `color = ...` пишет в выход фрагментного шейдера
- **Встроенные значения** - `SE_VERTEX_ID` и `SE_INSTANCE_ID` отображаются в `gl_VertexID` / `gl_InstanceID`, `gl_VertexIndex` / `gl_InstanceIndex` (Vulkan) или `SV_VertexID` / `SV_InstanceID`
- **Uniform-блоки** - `uniform block Name inst { ... }` становится блоком `std140`, UBO в descriptor set или `cbuffer`
- **Привязки Vulkan - автоматически** - descriptor set'ы и binding'и назначаются за вас; скалярные uniform'ы упаковываются в блок push-констант (бюджет 128 байт), а переполнение, массивы и uniform'ы пользовательских структур получают свой UBO
- **Явное размещение** - `uniform(set = 2, binding = 5)` закрепляет блок, сэмплер или uniform для Vulkan; автоматические binding'и обходят его
- **Location'ы varying в Vulkan** - входы фрагментного шейдера берут location выхода вершинного шейдера с тем же именем; матрицы занимают по одному location на столбец
- **Массивы сэмплеров в GL 3.3** - `texture(uTex[i], uv)` с динамическим индексом переписывается в сгенерированный помощник на `switch`
- **HLSL - с конвертацией, а не только объявления** - ресурсы (`Texture*` + `SamplerState` с `t#` / `s#`, `cbuffer` с `b#`), структуры стадий с семантиками `TEXCOORD#` / `SV_*`, которые совпадают между стадиями, и тела функций, переведённые в HLSL: типы (`vec4` в `float4`), `texture()` в `.Sample()`, `a * b` для матриц и векторов в `mul(a, b)`, члены блоков без префикса экземпляра, переименованные встроенные функции (`mix` в `lerp`, `fract` в `frac`, ...)
- **Комментарии где угодно** - после объявления, между объявлениями, внутри uniform-блоков и вспомогательных функций
- **Проброс «сырого» кода** - вспомогательные функции, структуры, константы и строки `#define` переносятся без изменений
- **Память и файлы** - транслируйте строку или файл; строки возвращаются как обычный `char *`, который освобождается одним вызовом
- **Ошибки с позициями** - ошибки разбора сообщают номер строки; упавшая стадия не скрывает удачную
- **Без глобального состояния** - независимые трансляции можно выполнять одновременно в разных потоках
- **Без зависимостей** - чистый C11 и стандартная библиотека, чтение файлов через mmap

---

## Установка

REAS - небольшая библиотека из четырёх `.c` файлов. Соберите её через CMake или добавьте `source/*.c` в свою сборку.

```sh
cmake -B build
cmake --build build
```

По умолчанию получается статическая библиотека. Тип библиотеки выбирается опцией `REAS_BUILD_SHARED`:

```sh
cmake -B build -DREAS_BUILD_SHARED=OFF    # статическая:  libreas.a / reas.lib   (по умолчанию)
cmake -B build -DREAS_BUILD_SHARED=ON     # динамическая: libreas.so / libreas.dylib / reas.dll
```

| Платформа | Компилятор                                        | Статическая | Динамическая                                    |
| --------- | ------------------------------------------------- | ----------- | ----------------------------------------------- |
| Linux     | GCC, Clang                                        | `libreas.a` | `libreas.so`                                    |
| macOS     | Clang                                             | `libreas.a` | `libreas.dylib`                                 |
| Windows   | MinGW-w64 (нативно или кросс-компиляция из Linux) | `libreas.a` | `reas.dll` + библиотека импорта `libreas.dll.a` |
| Windows   | clang-cl                                          | `reas.lib`  | `reas.dll` + библиотека импорта `reas.lib`      |

В заголовках на Windows нет маркеров `dllexport`; DLL собирается с `WINDOWS_EXPORT_ALL_SYMBOLS`, поэтому доступны все функции `reas.h`, `reas_ast.h`, `reas_codegen.h` и `reas_str.h`.

> **MSVC `cl.exe` не поддерживается:** `reas_codegen.c` использует GNU statement expressions. Используйте MinGW-w64 или clang-cl. Если CMake видит `cl.exe`, он останавливается с пояснением (`-DREAS_ALLOW_CL_EXE=ON` позволяет всё равно попробовать).

### Опции CMake

| Опция                     | По умолчанию | Смысл                                                    |
| ------------------------- | ------------ | -------------------------------------------------------- |
| `REAS_BUILD_SHARED`       | `OFF`        | динамическая библиотека вместо статической               |
| `REAS_BUILD_TESTS`        | `OFF`        | собрать набор тестов на doctest (нужен компилятор C++17) |
| `REAS_ENABLE_SANITIZERS`  | `OFF`        | AddressSanitizer + UBSan (GCC / Clang на Linux и macOS)  |
| `REAS_WARNINGS_AS_ERRORS` | `OFF`        | `-Werror` / `/WX`                                        |
| `REAS_INSTALL`            | `ON`         | генерировать правила установки                           |
| `REAS_ALLOW_CL_EXE`       | `OFF`        | не останавливаться на `cl.exe`                           |

### Пресеты

В `CMakePresets.json` лежат готовые конфигурации (CMake 3.21+):

```sh
cmake --list-presets
cmake --preset linux-shared
cmake --build --preset linux-shared
ctest --preset linux-shared
```

| Пресет                                     | Результат                                                           |
| ------------------------------------------ | ------------------------------------------------------------------- |
| `linux-static`, `linux-shared`             | `libreas.a`, `libreas.so`                                           |
| `linux-asan`                               | статическая, Debug, AddressSanitizer + UBSan                        |
| `macos-static`, `macos-shared`             | `libreas.a`, `libreas.dylib`                                        |
| `mingw-cross-static`, `mingw-cross-shared` | Windows `libreas.a`, `reas.dll`, собранные на Linux через MinGW-w64 |
| `mingw-static`, `mingw-shared`             | то же, но MinGW-w64 прямо на Windows                                |
| `clangcl-static`, `clangcl-shared`         | `reas.lib`, `reas.dll` через clang-cl на Windows                    |

### Кросс-компиляция под Windows из Linux

```sh
cmake -B build/win -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw-w64.cmake -DREAS_BUILD_SHARED=ON
cmake --build build/win
```

Сначала установите компиляторы (Debian / Ubuntu: `gcc-mingw-w64-x86-64 g++-mingw-w64-x86-64`). Для 32-битной Windows добавьте `-DREAS_MINGW_TRIPLET=i686-w64-mingw32`. Если установлен Wine, `ctest` запустит тестовый бинарник Windows через него.

### Использование в проекте

```sh
cmake --install build --prefix /usr/local
```

```cmake
find_package(reas CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE reas::reas)
```

или, если исходники лежат в вашем дереве:

```cmake
add_subdirectory(reas)
target_link_libraries(my_app PRIVATE reas::reas)
```

### Без CMake

```sh
cc -std=c11 main.c source/*.c -o app
```

---

## Примеры

### Трансляция строки

`reas_translate_source` разбирает текст и генерирует обе стадии для одной цели. Результат владеет своими строками; освободите его через `reas_result_free`.

```c
#include "reas.h"

reas_result_t r = reas_translate_source(src, REAS_TARGET_VULKAN);

if (!r.ok)
{
    fprintf(stderr, "translation failed: %s\n", r.error);
    reas_result_free(&r);
    return;
}

compile_vertex(r.vertex.source);       // GLSL 450, готов для glslang / shaderc
compile_fragment(r.fragment.source);

reas_result_free(&r);
```

### Трансляция файла

```c
reas_result_t r = reas_translate_file("shaders/basic.reas", REAS_TARGET_OPENGL33);
if (r.ok)
    printf("%s\n%s\n", r.vertex.source, r.fragment.source);
reas_result_free(&r);
```

### Все цели сразу

Разбирает исходник один раз и генерирует все три цели - удобно для конвейера ассетов, который поставляет все варианты:

```c
reas_all_targets_t all = reas_translate_all(src);

if (all.gl33.ok)   save("basic.gl33.vert", all.gl33.vertex.source);
if (all.vulkan.ok) save("basic.vk.vert",   all.vulkan.vertex.source);
if (all.hlsl.ok)   save("basic.hlsl.vert", all.hlsl.vertex.source);

reas_all_targets_free(&all);
```

### Ошибки и частичные результаты

`reas_result_t.ok` равно `true` только если сгенерированы **обе** стадии. У каждой стадии есть свои `ok` и `error`, поэтому шейдер с хорошей вершинной стадией и без фрагментной всё равно отдаст вам исходник вершинной:

```c
reas_result_t r = reas_translate_source(src, REAS_TARGET_HLSL);

if (!r.ok)
{
    puts(r.error);                     // "[fragment] No fragment stage"
    if (r.vertex.ok)
        use(r.vertex.source);          // по-прежнему корректен
}
reas_result_free(&r);
```

Ошибки разбора относятся ко всему результату и называют проблемную строку:

| Вход                               | `error`                                                                   |
| ---------------------------------- | ------------------------------------------------------------------------- |
| `NULL` или `""`                    | `Empty source passed to reas_translate_source`                            |
| текст, не начинающийся с `shader`  | `Expected 'shader' at top level (line N)`                                 |
| `shader` без имени                 | `Expected shader name after 'shader'`                                     |
| стадия без `{`                     | `Expected '{' after 'vertex'`                                             |
| файл, который не удалось прочитать | `Could not read file: <path>`                                             |
| нет блока `vertex` / `fragment`    | `[vertex] No vertex stage ...` и / или `[fragment] No fragment stage ...` |

### Как писать шейдер

Файл `.reas` - это GLSL, разложенный по стадиям. Объявления входов, выходов и uniform'ов пишутся **до** `void main()`, **по одному объявлению на строку**; всё остальное до `main()` (вспомогательные функции, структуры, константы, `#define`) передаётся как есть.

```reas
shader Lit
{
    vertex
    {
        in vec3 aPos;
        in vec3 aNormal;

        out vec3 vNormal;
        flat out int vInstance;

        uniform mat4 uViewProj;
        uniform mat4 uModel;

        void main()
        {
            vNormal = aNormal;
            vInstance = SE_INSTANCE_ID;
            position = uViewProj * uModel * vec4(aPos, 1.0);
        }
    }

    fragment
    {
        in vec3 vNormal;
        flat in int vInstance;

        out vec4 color;

        void main()
        {
            color = vec4(normalize(vNormal) * 0.5 + 0.5, 1.0);
        }
    }
}
```

| Объявление                          | Смысл                                                                                        |
| ----------------------------------- | -------------------------------------------------------------------------------------------- |
| `in type name;`                     | атрибут вершины / varying фрагментного шейдера                                               |
| `out type name;`                    | varying вершинного шейдера / render target фрагментного                                      |
| `flat in` / `flat out`              | плоская интерполяция (используйте на varying; GLSL не разрешает `flat` на атрибутах вершины) |
| `uniform type name;`                | uniform; `type name[N]` задаёт массив                                                        |
| `uniform block Name inst { ... }`   | uniform-блок, имя экземпляра необязательно                                                   |
| `uniform(set = S, binding = B) ...` | явное размещение для Vulkan                                                                  |

Типы: `float int uint bool double`, `vec2-4`, `ivec2-4`, `uvec2-4`, `bvec2-4`, `dvec2-4`, `mat2-4`, `matNxM`, `sampler2D sampler2DArray samplerCube sampler2DShadow samplerCubeArray sampler3D sampler2DMS usampler2D isampler2D`. Uniform любого другого типа (например, ваша `struct`) передаётся как «сырой» код.

Комментарии `//` и `/* */` допустимы где угодно: на отдельной строке, после объявления (`in vec3 aPos; // position`), внутри uniform-блока. Комментарии у объявлений в вывод не попадают; комментарии внутри `main()` и вспомогательных функций сохраняются.

Для OpenGL 3.3 и Vulkan `position = ...` и `color = ...` переписываются только когда это простое присваивание (`position = x;`), но не для `position.x = ...` и не для `position += ...`. Цель HLSL переписывает и `position.xy = ...`.

### Алиасы и встроенные значения

| В `.reas`        | OpenGL 3.3              | Vulkan                  | HLSL                                                        |
| ---------------- | ----------------------- | ----------------------- | ----------------------------------------------------------- |
| `position = v;`  | `gl_Position = v;`      | `gl_Position = v;`      | `output.position = v;`                                      |
| `color = v;`     | пишет в выход фрагмента | пишет в выход фрагмента | `output.<первый out> = v;` (`output.color`, если `out` нет) |
| `SE_VERTEX_ID`   | `gl_VertexID`           | `gl_VertexIndex`        | `input.SE_VERTEX_ID` (`SV_VertexID`)                        |
| `SE_INSTANCE_ID` | `gl_InstanceID`         | `gl_InstanceIndex`      | `input.SE_INSTANCE_ID` (`SV_InstanceID`)                    |

`color` пишет в **первый** `out`, объявленный во фрагментной стадии, поэтому `out vec4 color;` - самый простой и переносимый способ объявить выход. Если `out` нет вообще, `color = ...` (или `outColor = ...`) пишет в выход, который REAS объявит за вас: `out vec4 outColor;` в OpenGL 3.3 и Vulkan, `float4 color : SV_Target` в HLSL.

### Uniform-блоки

```reas
uniform block Camera cam
{
    mat4 view;
    mat4 proj;
}
```

```glsl
// OpenGL 3.3
layout(std140) uniform Camera {
    mat4 view;
    mat4 proj;
} cam;

// Vulkan
layout(set = 0, binding = 0) uniform Camera {
    mat4 view;
    mat4 proj;
} cam;
```

```hlsl
// HLSL
cbuffer Camera : register(b0) {
    float4x4 view;
    float4x4 proj;
};
```

Открывающая скобка может стоять на строке заголовка (`uniform block Camera cam {`), а блок можно записать в одну строку (`uniform block Small { vec4 a; float b; }`). Блок с одним и тем же именем в обеих стадиях получает в Vulkan общий binding. Комментарии внутри блока допустимы.

### Vulkan: set'ы, binding'и и push-константы

Для Vulkan REAS сам раскладывает ресурсы в фиксированном порядке:

| Ресурс                                     | Куда попадает                                                                 |
| ------------------------------------------ | ----------------------------------------------------------------------------- |
| uniform-блоки                              | descriptor set 0 (если есть), binding 0, 1, 2 ... в порядке первого появления |
| uniform'ы `sampler*`                       | следующий свободный set, binding 0, 1, 2 ...                                  |
| массивы и uniform'ы пользовательских типов | следующий свободный set, по одному UBO на uniform (`_U_<name>_Block`)         |
| все остальные uniform'ы                    | один блок `push_constant`, общий для обеих стадий                             |

Ненужные set'ы не выделяются: у шейдера только с сэмплерами они окажутся в set 0.

У блока push-констант **бюджет 128 байт**, он считается по настоящим смещениям `std430`: `float` / `int` / `uint` / `bool` занимают 4 байта, `vec2` 8, `vec3` 12 (выравнивание 16), `vec4` 16, `mat2` 16, `mat3` 48, `mat4` 64, плюс отступы выравнивания. Uniform, который уже не помещается, переезжает в собственный UBO, так что ничего не теряется:

```reas
uniform mat4 uA;      // push-константа
uniform mat4 uB;      // push-константа, бюджет теперь исчерпан
uniform mat4 uC;      // переполнение
```

```glsl
layout(push_constant) uniform _ScalarPC {
    mat4 uA;
    mat4 uB;
};
layout(set = 0, binding = 0) uniform _U_uC_Block { mat4 uC; };
```

Один и тот же блок `_ScalarPC` пишется в обе стадии, поэтому диапазон push-констант совпадает. Uniform, объявленный в обеих стадиях, попадает в блок один раз.

Varying получают явные location'ы. Выходы вершинного шейдера нумеруются в порядке объявления (`mat4` занимает четыре), а каждый вход фрагментного шейдера берёт location выхода вершинного с тем же именем, в каком бы порядке вы его ни объявили.

### Явные set и binding

```reas
uniform(set = 3, binding = 7) block Lights lights
{
    vec4 dir;
    vec4 col;
}

uniform(set = 4, binding = 0) sampler2D uA;        // set 4, binding 0
uniform(set = 4) sampler2D uB;                     // set 4, binding 1 - обходит занятый 0
```

Явные binding'и резервируются первыми. Элемент, закреплённый только по `set`, получает наименьший свободный binding этого set'а, а автоматические set'ы обходят закреплённые. Если set указан без binding, нумерация начинается с binding 0.

Цели OpenGL 3.3 и HLSL не знают про set'ы, поэтому просто отбрасывают аннотацию (регистры HLSL нумеруются в порядке объявления).

### Массивы сэмплеров

```reas
uniform sampler2D uLayers[16];
...
color = texture(uLayers[vMaterial], vUV);
```

Vulkan сохраняет и массив, и вызов. Для OpenGL 3.3 генерируется помощник, потому что GLSL 330 не умеет индексировать массив сэмплеров неконстантным значением:

```glsl
vec4 sample_uLayers(int slot, vec2 uv) {
    switch (slot) {
        case 0: return texture(uLayers[0], uv);
        ...
        case 15: return texture(uLayers[15], uv);
    }
    return texture(uLayers[0], uv);
}

color = sample_uLayers(vMaterial, vUV);
```

В помощнике по одному `case` на каждый элемент объявленного массива (`uLayers[16]` даёт 16 `case`, `uLayers[4]` даёт 4); если размер не является простым числом, берётся 16. На каждый массив создаётся один помощник, сколько бы раз он ни использовался. Обычные вызовы `texture(uTex, uv)` не затрагиваются. Для HLSL массив сэмплеров становится массивом текстур, занимающим по одному регистру `t#` на элемент, с одним общим `SamplerState`.

### «Сырой» код

Всё в стадии, что не является распознанным объявлением или `main()`, переносится без изменений, по порядку, перед `main()`:

```reas
#define SCALE 2.0
const float PI = 3.14159;

struct Light
{
    vec3 pos;
    vec3 col;
};

uniform Light uLights[4];

float twice(float x) { return x * 2.0; }
```

Для Vulkan `uniform` пользовательского типа вынимается из «сырого» кода в собственный UBO (`layout(set = N, binding = M) uniform _U_uLights_Block { Light uLights[4]; };`). Для OpenGL 3.3 он передаётся как есть.

### Что генерирует цель HLSL

Для `basic.reas` стадия пикселей получается такой:

```hlsl
Texture2D uTex : register(t0);
SamplerState uTex_Smp : register(s0);
struct PS_IN {
    float4 position : SV_Position;
    float2 vUV : TEXCOORD0;
};

struct PS_OUT {
    float4 color : SV_Target;
};

PS_OUT main(PS_IN input) {
    PS_OUT output;

            output.color = uTex.Sample(uTex_Smp, input.vUV);
        
    return output;
}
```

а у вершинной стадии есть `cbuffer ReasUniforms : register(b0) { float4x4 uMVP; }`, `VS_IN`, `VS_OUT` и тело `output.position = mul(float4(input.aPos, 1.0), uMVP);`. Содержимое вашего `void main()` становится телом сгенерированного `main`; `return;` внутри него возвращает структуру вывода.

**Интерфейс.** Входы и выходы - члены `VS_IN` / `VS_OUT` / `PS_IN` / `PS_OUT`, обращения к ним записываются как `input.name` и `output.name`. `VS_IN` нумеруется с `TEXCOORD0`; `VS_OUT` тоже с `TEXCOORD0`, а каждый вход пикселей берёт семантику выхода вершины с тем же именем, поэтому стадии всегда совпадают. `mat4` занимает четыре индекса, массив - по одному на элемент. Для `flat` varying добавляется `nointerpolation`. Выходы пикселей - `SV_Target`, `SV_Target1`, `SV_Target2` ... в порядке объявления; запись в `gl_FragDepth` добавляет член `float depth : SV_Depth`.

**Ресурсы.** Каждый `sampler*` становится текстурой плюс `SamplerState <name>_Smp`; массив сэмплеров - массивом текстур, занимающим по одному регистру `t#` на элемент. Блоки становятся `cbuffer` (`b0`, `b1`, ...), а обычные uniform'ы стадии собираются в ещё один `cbuffer ReasUniforms`. Члены блока в HLSL глобальны, поэтому `cam.proj` записывается как `proj`.

**Тела функций и вспомогательный код** конвертируются как текст:

| GLSL                                                         | HLSL                                                                                                                                                              |
| ------------------------------------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `vec2` `vec3` `vec4`                                         | `float2` `float3` `float4`                                                                                                                                        |
| `ivec2-4`, `uvec2-4`, `bvec2-4`, `dvec2-4`                   | `int2-4`, `uint2-4`, `bool2-4`, `double2-4`                                                                                                                       |
| `mat2` `mat3` `mat4`                                         | `float2x2` `float3x3` `float4x4`                                                                                                                                  |
| `matCxR` (C столбцов, R строк)                               | `floatCxR`: в HLSL-коде матрица хранится транспонированной, поэтому `m[i]` по-прежнему столбец `i`                                                                |
| `texture(tex, uv)`                                           | `tex.Sample(tex_Smp, uv)`; `tex[i]` для массивов                                                                                                                  |
| `textureLod(tex, uv, lod)`                                   | `tex.SampleLevel(tex_Smp, uv, lod)`                                                                                                                               |
| `a * b`, где `a` или `b` - матрица                           | `mul(b, a)`: операнды меняются местами, так как матрицы транспонированы; матрицы в cbuffer объявлены `row_major`, поэтому загружаются те же байты, что и для GLSL |
| `mix` `fract` `mod` `dFdx` `dFdy` `inversesqrt` `atan(y, x)` | `lerp` `frac` `reas_mod` (семантика GLSL) `ddx` `ddy` `rsqrt` `atan2`                                                                                             |
| `gl_Position` `gl_FragCoord` `gl_FragDepth`                  | `output.position` `input.position` `output.depth`                                                                                                                 |

Типы сэмплеров отображаются в текстуры так:

| GLSL                                                   | HLSL                                  |
| ------------------------------------------------------ | ------------------------------------- |
| `sampler2D`                                            | `Texture2D`                           |
| `sampler2DArray`                                       | `Texture2DArray`                      |
| `samplerCube`, `samplerCubeArray`                      | `TextureCube`, `TextureCubeArray`     |
| `sampler3D`                                            | `Texture3D`                           |
| `sampler2DShadow` и прочие сэмплеры                    | `Texture2D`                           |
| `usampler2D`, `isampler2D` (и остальные целочисленные) | `Texture2D<uint4>`, `Texture2D<int4>` |

`*` превращается в `mul` только когда REAS знает, что операнд - матрица: uniform, вход, член блока, локальная переменная или параметр функции, объявленные как `mat*`, конструктор `mat*(...)` или результат предыдущего `mul` в том же выражении. Результат произвольного вызова функции неизвестен, поэтому `rotation(a) * v` остаётся обычным `*`.

### Низкоуровневое API

`reas_translate_*` - это разбор и генерация за один шаг. Обе половины тоже публичны, что удобно, чтобы транслировать один шейдер под несколько целей без повторного разбора или чтобы посмотреть, что нашёл парсер:

```c
reas_shader_ast_t ast = reas_parse(src);

if (ast.parse_error)
    fprintf(stderr, "%s\n", ast.parse_error);
else
{
    printf("shader %s: %zu vertex variables, %zu uniform blocks\n",
           ast.name, ast.vertex.var_count, ast.vertex.ubo_count);

    reas_result_t vk = reas_compile(&ast, REAS_TARGET_VULKAN);
    reas_result_t gl = reas_compile(&ast, REAS_TARGET_OPENGL33);
    /* ... */
    reas_result_free(&vk);
    reas_result_free(&gl);
}

reas_shader_ast_free(&ast);
```

---

## Справочник API

### `reas.h`

| Функция                                 | Возвращает                                                                                   |
| --------------------------------------- | -------------------------------------------------------------------------------------------- |
| `reas_translate_source(source, target)` | `reas_result_t`                                                                              |
| `reas_translate_file(path, target)`     | `reas_result_t` (ошибка `Could not read file: ...`, если файл не прочитан)                   |
| `reas_translate_all(source)`            | `reas_all_targets_t` с результатами `gl33`, `vulkan` и `hlsl`; исходник разбирается один раз |
| `reas_target_name(target)`              | читаемое имя цели, `"Unknown"` для всего остального                                          |
| `reas_stage_free(&stage)`               | освобождает `source` и `error` и обнуляет стадию; `NULL` допустим                            |
| `reas_result_free(&result)`             | освобождает обе стадии, `name` и `error`, обнуляет результат; `NULL` допустим                |
| `reas_all_targets_free(&all)`           | освобождает все три результата; `NULL` допустим                                              |

| Тип                  | Поля                                                                                   |
| -------------------- | -------------------------------------------------------------------------------------- |
| `reas_target_t`      | `REAS_TARGET_OPENGL33` (0), `REAS_TARGET_VULKAN` (1), `REAS_TARGET_HLSL` (2)           |
| `reas_stage_t`       | `char *source`, `bool ok`, `char *error`                                               |
| `reas_result_t`      | `reas_stage_t vertex`, `reas_stage_t fragment`, `bool ok`, `char *name`, `char *error` |
| `reas_all_targets_t` | `reas_result_t gl33`, `vulkan`, `hlsl`                                                 |

`reas_result_t.ok` равно `true` только если обе стадии `ok`. `name` - имя шейдера (`NULL`, если исходник не удалось разобрать). У упавшей стадии `source == NULL`, а причина лежит в `error`; вторая стадия при этом не страдает. Все строки выделены через `malloc` и принадлежат результату.

### Парсер и кодогенератор

| Заголовок        | Функция                                                                                  | Назначение                                                                                                                 |
| ---------------- | ---------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------- |
| `reas_ast.h`     | `reas_parse(src)`                                                                        | разобрать текст `.reas` в `reas_shader_ast_t` (при ошибке заполняется `parse_error`)                                       |
| `reas_ast.h`     | `reas_shader_ast_init / reas_shader_ast_free`                                            | обнулить / освободить AST                                                                                                  |
| `reas_ast.h`     | `reas_parse_variable_decl(line, &var)`                                                   | разобрать одну строку объявления; освободите переменную через `reas_var_free`, даже если вернулось `false`                 |
| `reas_ast.h`     | `reas_is_known_glsl_type / reas_is_sampler_type`                                         | запросы о типах                                                                                                            |
| `reas_ast.h`     | `reas_location_slots_for(type)`                                                          | сколько location'ов занимает тип (`mat2` = 2, `mat3` = 3, `mat4` = 4, остальные 1)                                         |
| `reas_ast.h`     | `reas_glsl_scalar_pc_size(type)`                                                         | байты push-констант, засчитываемые в бюджет                                                                                |
| `reas_ast.h`     | `reas_glsl_type_to_hlsl / reas_glsl_sampler_to_hlsl`                                     | отображение типов                                                                                                          |
| `reas_codegen.h` | `reas_compile(&ast, target)`                                                             | сгенерировать обе стадии одной цели из AST                                                                                 |
| `reas_codegen.h` | `reas_gen_<opengl33\|vulkan\|hlsl>_<vertex\|fragment>(&ast)`                             | сгенерировать одну стадию                                                                                                  |
| `reas_str.h`     | `reas_sb_*`                                                                              | растущий строковый буфер (`init`, `init_cap`, `append`, `append_len`, `append_c`, `append_int`, `clear`, `detach`, `free`) |
| `reas_str.h`     | `reas_strdup`, `reas_strndup`, `reas_trim_dup`, `reas_starts_with`, `reas_is_ident_char` | строковые помощники                                                                                                        |
| `reas_str.h`     | `reas_replace_all`, `reas_replace_word`, `reas_replace_assignment_alias`                 | переписывание, которое используют генераторы                                                                               |
| `reas_str.h`     | `reas_load_file(path)`                                                                   | прочитать файл целиком (mmap); `NULL` при ошибке, `""` для пустого файла                                                   |

В `reas.h` есть защита `extern "C"` для C++. В остальных заголовках её нет; из C++ подключайте их внутри `extern "C" { ... }`.

### Память и ограничения

Глобального состояния нет: каждый вызов выделяет нужное и возвращает вам. Входные данные никогда не изменяются. Независимые трансляции можно выполнять одновременно.

| Ограничение                                     | Значение                                                          |
| ----------------------------------------------- | ----------------------------------------------------------------- |
| Бюджет push-констант Vulkan                     | 128 байт (`VULKAN_PUSH_CONSTANT_BUDGET_BYTES` в `reas_codegen.c`) |
| Слотов массива сэмплеров в помощнике OpenGL 3.3 | объявленный размер (16, если он не простое число)                 |
| Длина типа / имени поля uniform-блока           | по 127 символов                                                   |

---

## Тесты

Тесты написаны на [doctest](https://github.com/doctest/doctest). Библиотека на C11 собирается как `reas`, а тестовые случаи - C++ файлы, вызывающие публичное API (и низкоуровневые заголовки). С CMake, из корня проекта:

```sh
cmake -B build -DREAS_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

В `ctest` есть одна запись на всё (`reas`) и по одной на каждый набор: `reas.api`, `reas.ast-utils`, `reas.str`, `reas.parser`, `reas.opengl33`, `reas.vulkan`, `reas.hlsl`, `reas.regressions`. Бинарник doctest принимает и обычные опции:

```sh
./build/bin/reas_tests --test-suite=vulkan
./build/bin/reas_tests --test-case="*push constant*"
./build/bin/reas_tests --list-test-cases
```

Чтобы прогнать тесты под AddressSanitizer / UBSanitizer:

```sh
cmake -B build -DREAS_BUILD_TESTS=ON -DREAS_ENABLE_SANITIZERS=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

или просто `cmake --preset linux-asan && cmake --build --preset linux-asan && ctest --preset linux-asan`. С динамическими библиотеками тесты запускаются против `libreas.so` / `reas.dll` (`-DREAS_BUILD_SHARED=ON`).

Без CMake:

```sh
cc  -std=c11   -c source/*.c -I.
c++ -std=c++17 -pthread -I. -Itests tests/test_*.cxx reas*.o -o reas_tests
./reas_tests
```

| Набор         | Что покрывает                                                                                                                               |
| ------------- | ------------------------------------------------------------------------------------------------------------------------------------------- |
| `api`         | `reas.h`: все точки входа, тексты ошибок, частичные результаты, владение памятью, обработка `NULL`, BOM / CRLF, одновременное использование |
| `ast-utils`   | таблицы типов: известные типы, сэмплеры, слоты location'ов, размеры push-констант, отображение GLSL в HLSL                                  |
| `str`         | строковый буфер, обрезка, замена слов и присваиваний, загрузка файлов (пустой, большой, UTF-8, отсутствующий)                               |
| `parser`      | стадии, комментарии, ошибки с номерами строк, переменные, массивы, `flat`, «сырой» код, uniform-блоки, `uniform(set, binding)`              |
| `opengl33`    | location'ы, varying, блоки, алиасы, встроенные значения, объявления выходов, помощник массива сэмплеров, проброс кода                       |
| `vulkan`      | location'ы, push-константы и бюджет 128 байт, set'ы и binding'и, явное размещение, uniform'ы пользовательских типов                         |
| `hlsl`        | регистры, семантики, cbuffer'ы, отображение текстур, переименование встроенных функций, встроенные значения                                 |
| `regressions` | по одному случаю на каждый найденный и исправленный дефект, чтобы он не вернулся                                                            |

### Проверка сгенерированных шейдеров

Если установлен `glslangValidator` (`apt install glslang-tools`, Vulkan SDK, ...), CMake находит его и добавляет ещё одну группу тестов: каждый `tests/shaders/*.reas` транслируется под OpenGL 3.3, Vulkan и HLSL, а обе сгенерированные стадии прогоняются через валидатор (GLSL 330 core, Vulkan GLSL 450 в SPIR-V, HLSL в SPIR-V). Они называются `reas.glslang.<shader>.<target>`, например `reas.glslang.full.hlsl`. Так ловится то, что не видно при сравнении строк: вывод, который выглядит верным, но не компилируется. Добавьте `.reas` в `tests/shaders/`, и при следующей конфигурации он подхватится. Утилита `reas_dump <file.reas> <gl33|vulkan|hlsl> <prefix>`, которую используют эти тесты, удобна и сама по себе, чтобы посмотреть сгенерированный исходник. При кросс-компиляции проверка пропускается.

---

## Производительность

Исходник разбирается за один построчный проход, вывод собирается в растущих строковых буферах, а файлы читаются через mmap. Трансляция типичного шейдера под все три цели через `reas_translate_all` занимает десятки микросекунд: `tests/shaders/full.reas` (62 строки, uniform-блок, сэмплеры, вспомогательный код) показал около 45 мкс на вызов при `-O2` на машине разработки. Ваши цифры будут другими, но этого достаточно дёшево, чтобы транслировать и при загрузке, и в офлайн-конвейере ассетов.

---

## Где REAS особенно полезен

- Когда вы хотите писать каждый шейдер один раз и поставлять варианты для OpenGL, Vulkan и DirectX
- В игровых движках и инструментах на C
- Когда descriptor set'ы, binding'и и push-константы должен выбирать инструмент, а не человек вручную
- Когда важны минимальный размер и отсутствие зависимостей

## Где REAS уступает

- Это транслятор на уровне исходного кода, а не компилятор: он не проверяет типы и не валидирует шейдеры. Ошибки в вашем GLSL проявятся, когда драйвер или `glslang` скомпилирует сгенерированный текст
- Тела HLSL конвертируются как текст, по правилам, а не полным парсером. Произведения матриц превращаются в `mul()` только когда известно, что операнд - матрица (см. выше). `texelFetch`, `textureSize`, `textureGrad`, bias и `sampler2DShadow` переводятся (теневому сэмплеру нужен `SamplerComparisonState`); выборки с offset и проективные, `gl_VertexID` и подобные - нет. Целочисленные сэмплеры в HLSL нельзя читать через `Sample`, используйте `texelFetch`. Глубина clip space (`-1..1` в GL, `0..1` в D3D и Vulkan) и направление оси Y кадра не корректируются.
- Есть только стадии `vertex` и `fragment`; остальные блоки стадий пропускаются
- Одно объявление на строку
- `attribute` и `varying` разбираются, но не выводятся; пишите `in` / `out`
- Для OpenGL 3.3 и Vulkan `position` и `color` переписываются только для простых присваиваний
- Помощник массива сэмплеров в OpenGL 3.3 принимает координаты `vec2`, так что он подходит для массивов `sampler2D`
- Результат - исходный текст шейдера; REAS не создаёт SPIR-V или DXBC
- Для сборки под Windows нужен MinGW-w64 или clang-cl, но не `cl.exe`
