# REAS_Translator

![C](https://img.shields.io/badge/C-11-blue) [![DOCTEST](https://img.shields.io/badge/DOCTEST-v2.5.2-green)](tests/)

---

Shader translator for C11.

REAS (RabbitEngine Auto-translation of Shaders) is a small, practical source-to-source translator. Instead of maintaining one shader per graphics API, you describe a shader once in a `.reas` file - a `vertex` and a `fragment` stage written in GLSL with a few conveniences on top - and translate it at runtime or at build time into native shader source for OpenGL 3.3 (GLSL 330 core), Vulkan (GLSL 450) and DirectX (HLSL 5.0)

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

## Features

- **One source, three targets** - `REAS_TARGET_OPENGL33`, `REAS_TARGET_VULKAN`, `REAS_TARGET_HLSL`; translate for one target or for all of them in one call
- **Stages** - `shader Name { vertex { ... } fragment { ... } }`; unknown stage blocks are skipped
- **Aliases** - `position = ...` becomes `gl_Position` (or `output.position` in HLSL), `color = ...` writes the fragment output
- **Built-ins** - `SE_VERTEX_ID` and `SE_INSTANCE_ID` map to `gl_VertexID` / `gl_InstanceID`, `gl_VertexIndex` / `gl_InstanceIndex` (Vulkan) or `SV_VertexID` / `SV_InstanceID`
- **Uniform blocks** - `uniform block Name inst { ... }` becomes a `std140` block, a descriptor-set UBO or a `cbuffer`
- **Vulkan bindings, automatically** - descriptor sets and bindings are assigned for you; scalar uniforms are packed into a push constant block (128-byte budget) and overflow, arrays and struct uniforms get their own UBO
- **Explicit placement** - `uniform(set = 2, binding = 5)` pins a block, sampler or uniform for Vulkan; automatic bindings step around it
- **Vulkan varying locations** - fragment inputs take the location of the vertex output with the same name; matrices occupy one location per column
- **GL 3.3 sampler arrays** - `texture(uTex[i], uv)` with a dynamic index is rewritten into a generated `switch` helper
- **HLSL, converted and not just declared** - resources (`Texture*` + `SamplerState` with `t#` / `s#`, `cbuffer` with `b#`), stage structs with `TEXCOORD#` / `SV_*` semantics that line up between the stages, and function bodies converted to HLSL: types (`vec4` to `float4`), `texture()` to `.Sample()`, `a * b` between matrices and vectors to `mul(a, b)`, block members without the instance prefix, renamed intrinsics (`mix` to `lerp`, `fract` to `frac`, ...)
- **Comments anywhere** - after a declaration, between declarations, inside uniform blocks and helper functions
- **Raw code passthrough** - helper functions, structs, constants and `#define` lines are carried over untouched
- **Memory and files** - translate a string or a file; strings are returned as plain `char *` you free with one call
- **Errors with positions** - parse errors report the line; a failed stage does not hide the good one
- **No global state** - independent translations can run on different threads at the same time
- **No dependencies** - pure C11 and the standard library, mmap-based file reads

---

## Setup

REAS is a small library of four `.c` files. Build it with CMake or add `source/*.c` to your own build.

```sh
cmake -B build
cmake --build build
```

By default this produces a static library. Choose the library kind with `REAS_BUILD_SHARED`:

```sh
cmake -B build -DREAS_BUILD_SHARED=OFF    # static:  libreas.a / reas.lib   (default)
cmake -B build -DREAS_BUILD_SHARED=ON     # shared:  libreas.so / libreas.dylib / reas.dll
```

| Platform | Compiler                               | Static      | Shared                                      |
| -------- | -------------------------------------- | ----------- | ------------------------------------------- |
| Linux    | GCC, Clang                             | `libreas.a` | `libreas.so`                                |
| macOS    | Clang                                  | `libreas.a` | `libreas.dylib`                             |
| Windows  | MinGW-w64 (native or cross from Linux) | `libreas.a` | `reas.dll` + import library `libreas.dll.a` |
| Windows  | clang-cl                               | `reas.lib`  | `reas.dll` + import library `reas.lib`      |

On Windows the headers carry no `dllexport` markers; the DLL is built with `WINDOWS_EXPORT_ALL_SYMBOLS`, so every function of `reas.h`, `reas_ast.h`, `reas_codegen.h` and `reas_str.h` is available.

> **MSVC `cl.exe` is not supported:** `reas_codegen.c` uses GNU statement expressions. Use MinGW-w64 or clang-cl. CMake stops with an explanation if it sees `cl.exe` (`-DREAS_ALLOW_CL_EXE=ON` lets you try anyway).

### CMake options

| Option                    | Default | Meaning                                                   |
| ------------------------- | ------- | --------------------------------------------------------- |
| `REAS_BUILD_SHARED`       | `OFF`   | shared library instead of static                          |
| `REAS_BUILD_TESTS`        | `OFF`   | build the doctest test-suite (needs a C++17 compiler)     |
| `REAS_ENABLE_SANITIZERS`  | `OFF`   | AddressSanitizer + UBSan (GCC / Clang on Linux and macOS) |
| `REAS_WARNINGS_AS_ERRORS` | `OFF`   | `-Werror` / `/WX`                                         |
| `REAS_INSTALL`            | `ON`    | generate install rules                                    |
| `REAS_ALLOW_CL_EXE`       | `OFF`   | do not stop on `cl.exe`                                   |

### Presets

`CMakePresets.json` has ready-made configurations (CMake 3.21+):

```sh
cmake --list-presets
cmake --preset linux-shared
cmake --build --preset linux-shared
ctest --preset linux-shared
```

| Preset                                     | Result                                                        |
| ------------------------------------------ | ------------------------------------------------------------- |
| `linux-static`, `linux-shared`             | `libreas.a`, `libreas.so`                                     |
| `linux-asan`                               | static, Debug, AddressSanitizer + UBSan                       |
| `macos-static`, `macos-shared`             | `libreas.a`, `libreas.dylib`                                  |
| `mingw-cross-static`, `mingw-cross-shared` | Windows `libreas.a`, `reas.dll` built on Linux with MinGW-w64 |
| `mingw-static`, `mingw-shared`             | the same, with MinGW-w64 on Windows                           |
| `clangcl-static`, `clangcl-shared`         | `reas.lib`, `reas.dll` with clang-cl on Windows               |

### Cross-compiling for Windows from Linux

```sh
cmake -B build/win -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw-w64.cmake -DREAS_BUILD_SHARED=ON
cmake --build build/win
```

Install the compilers first (Debian / Ubuntu: `gcc-mingw-w64-x86-64 g++-mingw-w64-x86-64`). For 32-bit Windows add `-DREAS_MINGW_TRIPLET=i686-w64-mingw32`. If Wine is installed, `ctest` runs the Windows test binary through it.

### Using it from your project

```sh
cmake --install build --prefix /usr/local
```

```cmake
find_package(reas CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE reas::reas)
```

or, with the sources in your tree:

```cmake
add_subdirectory(reas)
target_link_libraries(my_app PRIVATE reas::reas)
```

### Without CMake

```sh
cc -std=c11 main.c source/*.c -o app
```

---

## Examples

### Translating a string

`reas_translate_source` parses the text and generates both stages for one target. The result owns its strings; release it with `reas_result_free`.

```c
#include "reas.h"

reas_result_t r = reas_translate_source(src, REAS_TARGET_VULKAN);

if (!r.ok)
{
    fprintf(stderr, "translation failed: %s\n", r.error);
    reas_result_free(&r);
    return;
}

compile_vertex(r.vertex.source);       // GLSL 450, ready for glslang / shaderc
compile_fragment(r.fragment.source);

reas_result_free(&r);
```

### Translating a file

```c
reas_result_t r = reas_translate_file("shaders/basic.reas", REAS_TARGET_OPENGL33);
if (r.ok)
    printf("%s\n%s\n", r.vertex.source, r.fragment.source);
reas_result_free(&r);
```

### All targets at once

Parses the source once and generates all three targets - handy for an asset pipeline that ships every variant:

```c
reas_all_targets_t all = reas_translate_all(src);

if (all.gl33.ok)   save("basic.gl33.vert", all.gl33.vertex.source);
if (all.vulkan.ok) save("basic.vk.vert",   all.vulkan.vertex.source);
if (all.hlsl.ok)   save("basic.hlsl.vert", all.hlsl.vertex.source);

reas_all_targets_free(&all);
```

### Errors and partial results

`reas_result_t.ok` is `true` only when **both** stages were generated. Each stage has its own `ok` and `error`, so a shader with a good vertex stage and no fragment stage still hands you the vertex source:

```c
reas_result_t r = reas_translate_source(src, REAS_TARGET_HLSL);

if (!r.ok)
{
    puts(r.error);                     // "[fragment] No fragment stage"
    if (r.vertex.ok)
        use(r.vertex.source);          // still valid
}
reas_result_free(&r);
```

Parse errors are reported on the whole result and name the offending line:

| Input                                  | `error`                                                                    |
| -------------------------------------- | -------------------------------------------------------------------------- |
| `NULL` or `""`                         | `Empty source passed to reas_translate_source`                             |
| text that does not start with `shader` | `Expected 'shader' at top level (line N)`                                  |
| `shader` without a name                | `Expected shader name after 'shader'`                                      |
| a stage without `{`                    | `Expected '{' after 'vertex'`                                              |
| a file that cannot be read             | `Could not read file: <path>`                                              |
| no `vertex` / `fragment` block         | `[vertex] No vertex stage ...` and / or `[fragment] No fragment stage ...` |

### Writing a shader

A `.reas` file is GLSL organised into stages. Declarations of inputs, outputs and uniforms go **before** `void main()`, **one declaration per line**; everything else before `main()` (helper functions, structs, constants, `#define`) is passed through as is.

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

| Declaration                         | Meaning                                                                                  |
| ----------------------------------- | ---------------------------------------------------------------------------------------- |
| `in type name;`                     | vertex attribute / fragment varying                                                      |
| `out type name;`                    | vertex varying / fragment render target                                                  |
| `flat in` / `flat out`              | flat interpolation (use it on varyings; GLSL does not allow `flat` on vertex attributes) |
| `uniform type name;`                | uniform; `type name[N]` makes an array                                                   |
| `uniform block Name inst { ... }`   | uniform block, instance name optional                                                    |
| `uniform(set = S, binding = B) ...` | explicit Vulkan placement                                                                |

Types: `float int uint bool double`, `vec2-4`, `ivec2-4`, `uvec2-4`, `bvec2-4`, `dvec2-4`, `mat2-4`, `matNxM`, `sampler2D sampler2DArray samplerCube sampler2DShadow samplerCubeArray sampler3D sampler2DMS usampler2D isampler2D`. A uniform of any other type (your own `struct`, for example) is passed through as raw code.

`//` and `/* */` comments are fine anywhere: on their own line, after a declaration (`in vec3 aPos; // position`), inside a uniform block. Comments on declarations are dropped from the output; comments inside `main()` and helper functions are kept.

For OpenGL 3.3 and Vulkan, `position = ...` and `color = ...` are rewritten only when they are a plain assignment (`position = x;`), not for `position.x = ...` or `position += ...`. The HLSL target also rewrites `position.xy = ...`.

### Aliases and built-ins

| In `.reas`       | OpenGL 3.3                  | Vulkan                      | HLSL                                                            |
| ---------------- | --------------------------- | --------------------------- | --------------------------------------------------------------- |
| `position = v;`  | `gl_Position = v;`          | `gl_Position = v;`          | `output.position = v;`                                          |
| `color = v;`     | assigns the fragment output | assigns the fragment output | `output.<first out> = v;` (`output.color` if there is no `out`) |
| `SE_VERTEX_ID`   | `gl_VertexID`               | `gl_VertexIndex`            | `input.SE_VERTEX_ID` (`SV_VertexID`)                            |
| `SE_INSTANCE_ID` | `gl_InstanceID`             | `gl_InstanceIndex`          | `input.SE_INSTANCE_ID` (`SV_InstanceID`)                        |

`color` writes the **first** `out` declared in the fragment stage, so `out vec4 color;` is the simplest and the most portable way to declare the output. With no `out` at all, `color = ...` (or `outColor = ...`) writes an output that REAS declares for you: `out vec4 outColor;` in OpenGL 3.3 and Vulkan, `float4 color : SV_Target` in HLSL.

### Uniform blocks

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

The opening brace may sit on the header line (`uniform block Camera cam {`) and the block may be written on a single line (`uniform block Small { vec4 a; float b; }`). A block that has the same name in both stages gets one shared binding in Vulkan. Comments are allowed inside the block.

### Vulkan: sets, bindings and push constants

For Vulkan REAS decides the resource layout for you, in a fixed order:

| Resource                       | Goes to                                                                      |
| ------------------------------ | ---------------------------------------------------------------------------- |
| uniform blocks                 | descriptor set 0 (if any), bindings 0, 1, 2 ... in order of first appearance |
| `sampler*` uniforms            | the next free set, bindings 0, 1, 2 ...                                      |
| arrays and user-typed uniforms | the next free set, one UBO per uniform (`_U_<name>_Block`)                   |
| every other uniform            | one `push_constant` block shared by both stages                              |

Sets that are never needed are never allocated: a shader with only samplers puts them in set 0.

The push constant block has a **128-byte budget**, counted with real `std430` offsets: `float` / `int` / `uint` / `bool` take 4 bytes, `vec2` 8, `vec3` 12 (aligned to 16), `vec4` 16, `mat2` 16, `mat3` 48, `mat4` 64, including alignment padding. A uniform that no longer fits moves to its own UBO, so nothing is ever lost:

```reas
uniform mat4 uA;      // push constant
uniform mat4 uB;      // push constant, the budget is now full
uniform mat4 uC;      // overflow
```

```glsl
layout(push_constant) uniform _ScalarPC {
    mat4 uA;
    mat4 uB;
};
layout(set = 0, binding = 0) uniform _U_uC_Block { mat4 uC; };
```

The same `_ScalarPC` block is written into both stages, so the push constant range is identical. A uniform declared in both stages appears once.

Varyings get explicit locations. Vertex outputs are numbered in declaration order (a `mat4` uses four), and every fragment input takes the location of the vertex output with the same name, whatever order you declared it in.

### Explicit set and binding

```reas
uniform(set = 3, binding = 7) block Lights lights
{
    vec4 dir;
    vec4 col;
}

uniform(set = 4, binding = 0) sampler2D uA;        // set 4, binding 0
uniform(set = 4) sampler2D uB;                     // set 4, binding 1 - skips the taken 0
```

Explicit bindings are reserved first. An item pinned with only a `set` takes the lowest free binding of that set, and automatic sets step around sets that were pinned. A set given without a binding starts at binding 0. The OpenGL 3.3 and HLSL targets have no sets, so they simply drop the annotation (HLSL numbers its registers in order of declaration).

### Sampler arrays

```reas
uniform sampler2D uLayers[16];
...
color = texture(uLayers[vMaterial], vUV);
```

Vulkan keeps the array and the call. OpenGL 3.3 gets a helper, because GLSL 330 cannot index a sampler array with a non-constant value:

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

The helper has one `case` per element of the declared array (`uLayers[16]` gives 16 cases, `uLayers[4]` gives 4); if the size is not a plain number it falls back to 16. One helper is generated per array, however often it is used. Plain `texture(uTex, uv)` calls are not touched. For HLSL a sampler array becomes an array of textures that uses one `t#` register per element, with one shared `SamplerState`.

### Raw code

Everything in a stage that is not a recognised declaration or `main()` is carried over unchanged, in order, before `main()`:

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

For Vulkan a `uniform` of a user-defined type is lifted out of the raw code into its own UBO (`layout(set = N, binding = M) uniform _U_uLights_Block { Light uLights[4]; };`). For OpenGL 3.3 it is passed through.

### What the HLSL target generates

For `basic.reas` the pixel stage comes out as:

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

and the vertex stage has `cbuffer ReasUniforms : register(b0) { float4x4 uMVP; }`, `VS_IN`, `VS_OUT` and the body `output.position = mul(float4(input.aPos, 1.0), uMVP);`. The inside of your `void main()` becomes the body of the generated `main`; `return;` in it returns the output struct.

**Interface.** Inputs and outputs are members of `VS_IN` / `VS_OUT` / `PS_IN` / `PS_OUT`, referenced as `input.name` and `output.name`. `VS_IN` is numbered from `TEXCOORD0`; `VS_OUT` is numbered from `TEXCOORD0` as well, and every pixel input takes the semantic of the vertex output with the same name, so the stages always match. A `mat4` takes four indices, an array one per element. `flat` varyings get `nointerpolation`. Pixel outputs are `SV_Target`, `SV_Target1`, `SV_Target2` ... in declaration order; writing `gl_FragDepth` adds a `float depth : SV_Depth` member.

**Resources.** Each `sampler*` becomes a texture plus `SamplerState <name>_Smp`; a sampler array becomes an array of textures that uses one `t#` register per element. Blocks become `cbuffer` (`b0`, `b1`, ...) and the plain uniforms of a stage share one more `cbuffer ReasUniforms`. Block members are globals in HLSL, so `cam.proj` is written as `proj`.

**Function bodies and helper code** are converted as text:

| GLSL                                                         | HLSL                                                                                                                                   |
| ------------------------------------------------------------ | -------------------------------------------------------------------------------------------------------------------------------------- |
| `vec2` `vec3` `vec4`                                         | `float2` `float3` `float4`                                                                                                             |
| `ivec2-4`, `uvec2-4`, `bvec2-4`, `dvec2-4`                   | `int2-4`, `uint2-4`, `bool2-4`, `double2-4`                                                                                            |
| `mat2` `mat3` `mat4`                                         | `float2x2` `float3x3` `float4x4`                                                                                                       |
| `matCxR` (C columns, R rows)                                 | `floatCxR`: HLSL code holds the transpose, so `m[i]` is still column `i`                                                               |
| `texture(tex, uv)`                                           | `tex.Sample(tex_Smp, uv)`; `tex[i]` for arrays                                                                                         |
| `textureLod(tex, uv, lod)`                                   | `tex.SampleLevel(tex_Smp, uv, lod)`                                                                                                    |
| `a * b` where `a` or `b` is a matrix                         | `mul(b, a)`: operands swap because matrices are transposed; cbuffer matrices are `row_major`, so you upload the same bytes as for GLSL |
| `mix` `fract` `mod` `dFdx` `dFdy` `inversesqrt` `atan(y, x)` | `lerp` `frac` `reas_mod` (GLSL semantics) `ddx` `ddy` `rsqrt` `atan2`                                                                  |
| `gl_Position` `gl_FragCoord` `gl_FragDepth`                  | `output.position` `input.position` `output.depth`                                                                                      |

Sampler types map to textures as follows:

| GLSL                                                        | HLSL                                  |
| ----------------------------------------------------------- | ------------------------------------- |
| `sampler2D`                                                 | `Texture2D`                           |
| `sampler2DArray`                                            | `Texture2DArray`                      |
| `samplerCube`, `samplerCubeArray`                           | `TextureCube`, `TextureCubeArray`     |
| `sampler3D`                                                 | `Texture3D`                           |
| `sampler2DShadow` and other samplers                        | `Texture2D`                           |
| `usampler2D`, `isampler2D` (and the other integer samplers) | `Texture2D<uint4>`, `Texture2D<int4>` |

A `*` is turned into `mul` only when REAS knows that an operand is a matrix: a uniform, an input, a block member, a local variable or a function parameter declared as `mat*`, a `mat*(...)` constructor, or the result of an earlier `mul` in the same expression. The result of an arbitrary function call is not known, so `rotation(a) * v` stays a plain `*`.

### Lower-level API

`reas_translate_*` is parse + compile in one step. The two halves are public as well, which is useful to translate the same shader to several targets without parsing it again or to inspect what the parser found:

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

## API Reference

### `reas.h`

| Function                                | Returns                                                                                  |
| --------------------------------------- | ---------------------------------------------------------------------------------------- |
| `reas_translate_source(source, target)` | `reas_result_t`                                                                          |
| `reas_translate_file(path, target)`     | `reas_result_t` (error `Could not read file: ...` if the file cannot be read)            |
| `reas_translate_all(source)`            | `reas_all_targets_t` with `gl33`, `vulkan` and `hlsl` results; the source is parsed once |
| `reas_target_name(target)`              | readable name of a target, `"Unknown"` for anything else                                 |
| `reas_stage_free(&stage)`               | frees `source` and `error` and zeroes the stage; `NULL` is fine                          |
| `reas_result_free(&result)`             | frees both stages, `name` and `error`, zeroes the result; `NULL` is fine                 |
| `reas_all_targets_free(&all)`           | frees all three results; `NULL` is fine                                                  |

| Type                 | Fields                                                                                 |
| -------------------- | -------------------------------------------------------------------------------------- |
| `reas_target_t`      | `REAS_TARGET_OPENGL33` (0), `REAS_TARGET_VULKAN` (1), `REAS_TARGET_HLSL` (2)           |
| `reas_stage_t`       | `char *source`, `bool ok`, `char *error`                                               |
| `reas_result_t`      | `reas_stage_t vertex`, `reas_stage_t fragment`, `bool ok`, `char *name`, `char *error` |
| `reas_all_targets_t` | `reas_result_t gl33`, `vulkan`, `hlsl`                                                 |

`reas_result_t.ok` is `true` only if both stages are `ok`. `name` is the shader name (`NULL` when the source could not be parsed). A stage that failed has `source == NULL` and its reason in `error`; the other stage is unaffected. All strings are `malloc`ed and owned by the result.

### Parser and code generator

| Header           | Function                                                                                 | Purpose                                                                                                                   |
| ---------------- | ---------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------- |
| `reas_ast.h`     | `reas_parse(src)`                                                                        | parse `.reas` text into a `reas_shader_ast_t` (`parse_error` is set on failure)                                           |
| `reas_ast.h`     | `reas_shader_ast_init / reas_shader_ast_free`                                            | zero / release an AST                                                                                                     |
| `reas_ast.h`     | `reas_parse_variable_decl(line, &var)`                                                   | parse one declaration line; release the variable with `reas_var_free` even if it returned `false`                         |
| `reas_ast.h`     | `reas_is_known_glsl_type / reas_is_sampler_type`                                         | type queries                                                                                                              |
| `reas_ast.h`     | `reas_location_slots_for(type)`                                                          | locations a type occupies (`mat2` = 2, `mat3` = 3, `mat4` = 4, others 1)                                                  |
| `reas_ast.h`     | `reas_glsl_scalar_pc_size(type)`                                                         | push constant bytes counted against the budget                                                                            |
| `reas_ast.h`     | `reas_glsl_type_to_hlsl / reas_glsl_sampler_to_hlsl`                                     | type mapping                                                                                                              |
| `reas_codegen.h` | `reas_compile(&ast, target)`                                                             | generate both stages of one target from an AST                                                                            |
| `reas_codegen.h` | `reas_gen_<opengl33\|vulkan\|hlsl>_<vertex\|fragment>(&ast)`                             | generate a single stage                                                                                                   |
| `reas_str.h`     | `reas_sb_*`                                                                              | growable string builder (`init`, `init_cap`, `append`, `append_len`, `append_c`, `append_int`, `clear`, `detach`, `free`) |
| `reas_str.h`     | `reas_strdup`, `reas_strndup`, `reas_trim_dup`, `reas_starts_with`, `reas_is_ident_char` | string helpers                                                                                                            |
| `reas_str.h`     | `reas_replace_all`, `reas_replace_word`, `reas_replace_assignment_alias`                 | rewriting used by the generators                                                                                          |
| `reas_str.h`     | `reas_load_file(path)`                                                                   | read a whole file (mmap); `NULL` on failure, `""` for an empty file                                                       |

`reas.h` has `extern "C"` guards for C++. The other headers do not; include them inside `extern "C" { ... }` from C++.

### Memory and limits

There is no global state: every call allocates what it needs and returns it to you. Input is never modified. Independent translations may run concurrently.

| Limit                                        | Value                                                               |
| -------------------------------------------- | ------------------------------------------------------------------- |
| Vulkan push constant budget                  | 128 bytes (`VULKAN_PUSH_CONSTANT_BUDGET_BYTES` in `reas_codegen.c`) |
| Sampler array slots in the OpenGL 3.3 helper | the declared size (16 if it is not a plain number)                  |
| Length of a uniform block field type / name  | 127 characters each                                                 |

---

## Tests

Tests use [doctest](https://github.com/doctest/doctest). The C11 library is built as `reas`, the test cases are C++ files that call the public API (and the lower-level headers). With CMake, from the project root:

```sh
cmake -B build -DREAS_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

`ctest` has one entry for everything (`reas`) and one per suite: `reas.api`, `reas.ast-utils`, `reas.str`, `reas.parser`, `reas.opengl33`, `reas.vulkan`, `reas.hlsl`, `reas.regressions`. The doctest binary takes the usual options too:

```sh
./build/bin/reas_tests --test-suite=vulkan
./build/bin/reas_tests --test-case="*push constant*"
./build/bin/reas_tests --list-test-cases
```

To run the tests under AddressSanitizer / UBSanitizer:

```sh
cmake -B build -DREAS_BUILD_TESTS=ON -DREAS_ENABLE_SANITIZERS=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

or simply `cmake --preset linux-asan && cmake --build --preset linux-asan && ctest --preset linux-asan`. With shared libraries the tests run against `libreas.so` / `reas.dll` (`-DREAS_BUILD_SHARED=ON`).

Without CMake:

```sh
cc  -std=c11   -c source/*.c -I.
c++ -std=c++17 -pthread -I. -Itests tests/test_*.cxx reas*.o -o reas_tests
./reas_tests
```

| Suite         | Covers                                                                                                                   |
| ------------- | ------------------------------------------------------------------------------------------------------------------------ |
| `api`         | `reas.h`: every entry point, error messages, partial results, ownership, `NULL` handling, BOM / CRLF, concurrent use     |
| `ast-utils`   | type tables: known types, samplers, location slots, push constant sizes, GLSL to HLSL mapping                            |
| `str`         | string builder, trimming, whole-word and assignment replacement, file loading (empty, large, UTF-8, missing)             |
| `parser`      | stages, comments, errors with line numbers, variables, arrays, `flat`, raw code, uniform blocks, `uniform(set, binding)` |
| `opengl33`    | locations, varyings, blocks, aliases, built-ins, output declarations, sampler array helper, passthrough                  |
| `vulkan`      | locations, push constants and the 128-byte budget, sets and bindings, explicit placement, user-typed uniforms            |
| `hlsl`        | registers, semantics, cbuffers, texture mapping, intrinsic renaming, built-ins                                           |
| `regressions` | one case per defect that was found and fixed, so it cannot come back                                                     |

### Validating the generated shaders

If `glslangValidator` is installed (`apt install glslang-tools`, the Vulkan SDK, ...), CMake finds it and adds one more group of tests: every `tests/shaders/*.reas` is translated for OpenGL 3.3, Vulkan and HLSL, and both generated stages go through the validator (GLSL 330 core, Vulkan GLSL 450 to SPIR-V, HLSL to SPIR-V). They are named `reas.glslang.<shader>.<target>`, for example `reas.glslang.full.hlsl`. This catches what string comparisons cannot: output that looks right but does not compile. Add a `.reas` file to `tests/shaders/` and it is picked up on the next configure. The helper `reas_dump <file.reas> <gl33|vulkan|hlsl> <prefix>` that these tests use is also handy to look at the generated source. Validation is skipped when cross-compiling.

---

## Performance

A source is parsed in one line-oriented pass, output is built in growable string buffers, and files are read through mmap. Translating a typical shader to all three targets with `reas_translate_all` takes tens of microseconds: `tests/shaders/full.reas` (62 lines, a uniform block, samplers, helper code) measured about 45 us per call at `-O2` on a development machine. Your numbers will differ, but it is cheap enough to translate at load time as well as in an offline asset pipeline.

---

## Where REAS is especially useful

- When you want to write each shader once and ship OpenGL, Vulkan and DirectX variants
- In game engines and tools written in C
- When descriptor sets, bindings and push constants should be decided by the tool, not by hand
- When minimal size and zero dependencies matter

## Where REAS falls short

- It is a source-level translator, not a compiler: it does not type-check or validate shaders. Errors in your GLSL show up when the driver or `glslang` compiles the generated text
- HLSL bodies are converted as text, with rules rather than a full parser. Matrix products become `mul()` only when an operand is known to be a matrix (see above). `texelFetch`, `textureSize`, `textureGrad`, bias and `sampler2DShadow` are translated (a shadow sampler needs a `SamplerComparisonState`); offset and projective texture functions, `gl_VertexID` and friends are not. Integer samplers cannot be `Sample`d in HLSL, use `texelFetch`. Clip-space depth (`-1..1` in GL, `0..1` in D3D and Vulkan) and the framebuffer Y direction are not adjusted.
- Only the `vertex` and `fragment` stages exist; other stage blocks are skipped
- One declaration per line
- `attribute` and `varying` are parsed but not emitted; write `in` / `out`
- For OpenGL 3.3 and Vulkan, `position` and `color` are rewritten for plain assignments only
- The OpenGL 3.3 sampler array helper takes `vec2` coordinates, so it fits `sampler2D` arrays
- Output is shader source text; REAS does not produce SPIR-V or DXBC
- Windows builds need MinGW-w64 or clang-cl, not `cl.exe`
