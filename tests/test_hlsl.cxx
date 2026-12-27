// DirectX backend: HLSL 5.0 declarations, registers, semantics and intrinsic renaming.
#include "test_common.hpp"

using namespace reas_test;

TEST_SUITE("hlsl")
{
    TEST_CASE("no GLSL directives in the output")
    {
        Out o = hlsl(shader(VS_MAIN, FS_MAIN));
        REQUIRE(o.ok);
        CHECK_FALSE(has(o.vs, "#version"));
        CHECK_FALSE(has(o.fs, "#version"));
        CHECK_FALSE(has(o.vs, "layout("));
        CHECK_FALSE(has(o.fs, "layout("));
    }

    TEST_CASE("stage structs and entry points")
    {
        Out o = hlsl(shader(VS_MAIN, FS_MAIN));
        REQUIRE(o.ok);

        CHECK(has(o.vs, "struct VS_IN {"));
        CHECK(has(o.vs, "struct VS_OUT {"));
        CHECK(has(o.vs, "float4 position : SV_Position;"));
        CHECK(has(o.vs, "VS_OUT main(VS_IN input) {"));
        CHECK(has(o.vs, "VS_OUT output;"));
        CHECK(has(o.vs, "return output;"));

        CHECK(has(o.fs, "struct PS_IN {"));
        CHECK(has(o.fs, "struct PS_OUT {"));
        CHECK(has(o.fs, "PS_OUT main(PS_IN input) {"));
        CHECK(has(o.fs, "PS_OUT output;"));
        CHECK(has(o.fs, "return output;"));
    }

    // ------------------------------------------------------------------ inputs and outputs

    TEST_CASE("vertex inputs become TEXCOORD semantics with HLSL types")
    {
        Out o = hlsl(shader_vs(
            "in vec3 aPos;\nin vec2 aUV;\nin vec4 aColor;\nin ivec4 aBones;\nin mat4 aM;"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "float3 aPos : TEXCOORD0;"));
        CHECK(has(o.vs, "float2 aUV : TEXCOORD1;"));
        CHECK(has(o.vs, "float4 aColor : TEXCOORD2;"));
        CHECK(has(o.vs, "int4 aBones : TEXCOORD3;"));
        CHECK(has(o.vs, "float4x4 aM : TEXCOORD4;"));
    }

    TEST_CASE("vertex outputs are members of VS_OUT")
    {
        Out o = hlsl(shader_vs("out vec2 vUV;\nout vec3 vN;"));
        REQUIRE(o.ok);

        const std::size_t out = where(o.vs, "struct VS_OUT {");
        REQUIRE(out != std::string::npos);
        const std::string tail = o.vs.substr(out);
        CHECK(has(tail, "float2 vUV : TEXCOORD"));
        CHECK(has(tail, "float3 vN : TEXCOORD"));
    }

    TEST_CASE("fragment inputs are members of PS_IN, numbered from zero")
    {
        Out o = hlsl(shader_fs("in vec2 vUV;\nin vec3 vN;"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "struct PS_IN {\n    float4 position : SV_Position;"));
        CHECK(has(o.fs, "float2 vUV : TEXCOORD0;"));
        CHECK(has(o.fs, "float3 vN : TEXCOORD1;"));
    }

    TEST_CASE("input names in the body are prefixed with input.")
    {
        Out o = hlsl(shader("in vec3 aPos;\nvoid main() { position = vec4(aPos, 1.0); }", FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "output.position = float4(input.aPos, 1.0);"));
    }

    TEST_CASE("fragment inputs in the body are prefixed with input.")
    {
        Out o = hlsl(
            shader(VS_MAIN,
                   "in vec2 vUV;\nout vec4 color;\nvoid main() { color = vec4(vUV, 0.0, 1.0); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "float4(input.vUV, 0.0, 1.0)"));
    }

    TEST_CASE("SE_VERTEX_ID and SE_INSTANCE_ID become system-value inputs when used")
    {
        Out o = hlsl(shader(
            "out float vV;\nout float vI;\n"
            "void main()\n{\n    vV = float(SE_VERTEX_ID);\n    vI = float(SE_INSTANCE_ID);\n"
            "    position = vec4(0.0);\n}",
            FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "uint SE_VERTEX_ID : SV_VertexID;"));
        CHECK(has(o.vs, "uint SE_INSTANCE_ID : SV_InstanceID;"));
        CHECK(has(o.vs, "float(int(input.SE_VERTEX_ID))"));
        CHECK(has(o.vs, "float(int(input.SE_INSTANCE_ID))"));
    }

    TEST_CASE("system-value inputs are omitted when unused")
    {
        Out o = hlsl(shader_vs("in vec3 aPos;"));
        REQUIRE(o.ok);
        CHECK_FALSE(has(o.vs, "SV_VertexID"));
        CHECK_FALSE(has(o.vs, "SV_InstanceID"));
    }

    TEST_CASE("only the used system value is declared")
    {
        Out o = hlsl(
            shader("out float vV;\nvoid main() { vV = float(SE_VERTEX_ID); position = vec4(0.0); }",
                   FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "SV_VertexID"));
        CHECK_FALSE(has(o.vs, "SV_InstanceID"));
    }

    TEST_CASE("fragment output: default PS_OUT member is color : SV_Target")
    {
        Out o = hlsl(shader(VS_MAIN, "void main() { color = vec4(1.0); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "struct PS_OUT {\n    float4 color : SV_Target;\n};"));
        CHECK(has(o.fs, "output.color = ((float4)(1.0));"));
    }

    TEST_CASE("fragment output: an explicit out named color")
    {
        Out o = hlsl(shader(VS_MAIN, "out vec4 color;\nvoid main() { color = vec4(1.0); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "struct PS_OUT {\n    float4 color : SV_Target;\n};"));
        CHECK(has(o.fs, "output.color = ((float4)(1.0));"));
    }

    // ------------------------------------------------------------------ textures

    TEST_CASE("a sampler becomes a texture plus a SamplerState with matching registers")
    {
        Out o = hlsl(shader_fs("uniform sampler2D uTex;"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "Texture2D uTex : register(t0);\nSamplerState uTex_Smp : register(s0);"));
    }

    TEST_CASE("texture and sampler registers count up independently of other resources")
    {
        Out o =
            hlsl(shader_fs("uniform sampler2D uA;\nuniform sampler2D uB;\nuniform sampler2D uC;"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "Texture2D uA : register(t0);\nSamplerState uA_Smp : register(s0);"));
        CHECK(has(o.fs, "Texture2D uB : register(t1);\nSamplerState uB_Smp : register(s1);"));
        CHECK(has(o.fs, "Texture2D uC : register(t2);\nSamplerState uC_Smp : register(s2);"));
    }

    TEST_CASE("sampler types map to texture types")
    {
        struct Case
        {
            const char *glsl;
            const char *hlsl;
        };

        const Case cases[] = {{"sampler2D", "Texture2D"},
                              {"sampler2DArray", "Texture2DArray"},
                              {"samplerCube", "TextureCube"},
                              {"samplerCubeArray", "TextureCubeArray"},
                              {"sampler3D", "Texture3D"},
                              {"sampler2DShadow", "Texture2D"}};

        for (const Case &c : cases)
        {
            CAPTURE(c.glsl);
            Out o = hlsl(shader_fs(std::string("uniform ") + c.glsl + " uS;"));
            REQUIRE(o.ok);
            CHECK(has(o.fs, std::string(c.hlsl) + " uS : register(t0);"));
            const bool shadow = std::string(c.glsl) == "sampler2DShadow";
            CHECK(has(o.fs, std::string(shadow ? "SamplerComparisonState" : "SamplerState") +
                                " uS_Smp : register(s0);"));
        }
    }

    TEST_CASE("vertex stage textures are declared too")
    {
        Out o = hlsl(shader_vs("uniform sampler2D uHeight;"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "Texture2D uHeight : register(t0);"));
        CHECK(has(o.vs, "SamplerState uHeight_Smp : register(s0);"));
    }

    // ------------------------------------------------------------------ constant buffers

    TEST_CASE("a uniform block becomes a cbuffer with HLSL field types")
    {
        Out o = hlsl(shader_vs(
            "uniform block Camera cam\n{\n    mat4 view;\n    mat4 proj;\n    vec4 eye;\n}"));
        REQUIRE(o.ok);
        CHECK(has(o.vs,
                  "cbuffer Camera : register(b0) {\n    row_major float4x4 view;\n    row_major float4x4 proj;\n    "
                  "float4 eye;\n};"));
    }

    TEST_CASE("blocks get consecutive b registers")
    {
        Out o = hlsl(shader_vs("uniform block A\n{\n    vec4 a;\n}\nuniform block B\n{\n    vec4 "
                               "b;\n}\nuniform block C\n{\n    vec4 c;\n}"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "cbuffer A : register(b0) {"));
        CHECK(has(o.vs, "cbuffer B : register(b1) {"));
        CHECK(has(o.vs, "cbuffer C : register(b2) {"));
    }

    TEST_CASE("plain uniforms are gathered into one extra cbuffer after the blocks")
    {
        Out o = hlsl(
            shader_vs("uniform block A\n{\n    vec4 a;\n}\nuniform block B\n{\n    vec4 b;\n}\n"
                      "uniform mat4 uMVP;\nuniform float uTime;\nuniform vec3 uDir;"));
        REQUIRE(o.ok);

        const std::size_t at = where(o.vs, "register(b2)");
        REQUIRE(at != std::string::npos);
        const std::string tail = o.vs.substr(at);
        CHECK(has(tail, "float4x4 uMVP;"));
        CHECK(has(tail, "float uTime;"));
        CHECK(has(tail, "float3 uDir;"));
    }

    TEST_CASE("the cbuffer of plain uniforms is called ReasUniforms")
    {
        Out o = hlsl(shader_fs("uniform vec4 uTint;"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "cbuffer ReasUniforms : register(b0) {"));
        CHECK_FALSE(has(o.fs, "SeasUniforms"));
    }

    TEST_CASE("plain uniforms alone use register b0")
    {
        Out o = hlsl(shader_fs("uniform vec4 uTint;\nuniform float uK;"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, ": register(b0) {\n    float4 uTint;\n    float uK;\n};"));
        CHECK(count(o.fs, "cbuffer") == 1);
    }

    TEST_CASE("no plain uniforms, no extra cbuffer")
    {
        Out o = hlsl(shader_fs("uniform sampler2D uTex;"));
        REQUIRE(o.ok);
        CHECK_FALSE(has(o.fs, "cbuffer"));
    }

    TEST_CASE("samplers never end up in a cbuffer")
    {
        Out o = hlsl(shader_fs("uniform sampler2D uTex;\nuniform vec4 uTint;"));
        REQUIRE(o.ok);
        const std::size_t cb = where(o.fs, "cbuffer");
        REQUIRE(cb != std::string::npos);
        CHECK_FALSE(has(o.fs.substr(cb), "uTex;"));
    }

    TEST_CASE("explicit set and binding do not influence HLSL registers")
    {
        Out o = hlsl(shader_vs("uniform(set = 2, binding = 5) block E\n{\n    vec4 e;\n}"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "cbuffer E : register(b0) {"));
        CHECK_FALSE(has(o.vs, "set"));
    }

    TEST_CASE("each stage numbers its own registers")
    {
        Out o = hlsl(shader("uniform block V\n{\n    vec4 v;\n}\n" + std::string(VS_MAIN),
                            "uniform block F\n{\n    vec4 f;\n}\n" + std::string(FS_MAIN)));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "cbuffer V : register(b0)"));
        CHECK(has(o.fs, "cbuffer F : register(b0)"));
    }

    // ------------------------------------------------------------------ intrinsics and builtins

    TEST_CASE("GLSL intrinsics are renamed in function bodies")
    {
        Out o = hlsl(shader(VS_MAIN,
                            "out vec4 color;\nvoid main()\n{\n"
                            "    float a = mix(0.0, 1.0, 0.5);\n"
                            "    float b = fract(1.5);\n"
                            "    float c = mod(5.0, 2.0);\n"
                            "    float d = dFdx(a);\n"
                            "    float e = dFdy(a);\n"
                            "    float f = inversesqrt(4.0);\n"
                            "    color = vec4(a, b, c, d + e + f);\n}"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "lerp(0.0, 1.0, 0.5)"));
        CHECK(has(o.fs, "frac(1.5)"));
        CHECK(has(o.fs, "reas_mod(5.0, 2.0)"));
        CHECK(has(o.fs, "ddx(a)"));
        CHECK(has(o.fs, "ddy(a)"));
        CHECK(has(o.fs, "rsqrt(4.0)"));

        CHECK_FALSE(has(o.fs, "mix("));
        CHECK_FALSE(has(o.fs, "fract("));
        CHECK_FALSE(has(o.fs, "dFdx("));
        CHECK_FALSE(has(o.fs, "dFdy("));
        CHECK_FALSE(has(o.fs, "inversesqrt("));
    }

    TEST_CASE("GLSL intrinsics are renamed in helper functions too")
    {
        Out o = hlsl(shader_fs("float helper(float x)\n{\n    return mix(x, fract(x), 0.5);\n}"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "return lerp(x, frac(x), 0.5);"));

        Out v = hlsl(shader_vs("float helper(float x)\n{\n    return mix(x, fract(x), 0.5);\n}"));
        REQUIRE(v.ok);
        CHECK(has(v.vs, "return lerp(x, frac(x), 0.5);"));
    }

    TEST_CASE("gl_ built-ins are mapped to the stage structs")
    {
        Out o = hlsl(shader("void main() { gl_Position = vec4(0.0); }",
                            "out vec4 color;\nvoid main()\n{\n"
                            "    vec4 p = gl_FragCoord;\n"
                            "    gl_FragDepth = 0.5;\n"
                            "    color = p;\n}"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "output.position = ((float4)(0.0));"));
        CHECK(has(o.fs, "float4 p = input.position;"));
        CHECK(has(o.fs, "output.depth = 0.5;"));

        // a built-in is rewritten once, never "output.output.position"
        CHECK_FALSE(has(o.vs, "output.output"));
        CHECK_FALSE(has(o.fs, "input.input"));
        CHECK_FALSE(has(o.fs, "output.output"));

        // writing the depth needs a matching member in PS_OUT
        CHECK(has(o.fs, "float depth : SV_Depth;"));
    }

    TEST_CASE("position.xy and other swizzle writes are rewritten too")
    {
        Out o = hlsl(shader("in vec3 aPos;\nvoid main() { position = vec4(aPos, 1.0); position.xy "
                            "= vec2(0.0); position.z *= 0.5; }",
                            FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "output.position.xy = ((float2)(0.0));"));
        CHECK(has(o.vs, "output.position.z *= 0.5;"));
        CHECK_FALSE(has(o.vs, "output.output"));
    }

    TEST_CASE("position and color aliases are rewritten to output members")
    {
        Out o = hlsl(
            shader("void main() { position = vec4(1.0); }", "void main() { color = vec4(0.5); }"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "output.position = ((float4)(1.0));"));
        CHECK(has(o.fs, "output.color = ((float4)(0.5));"));
    }

    TEST_CASE("helper functions and structs are passed through")
    {
        Out o = hlsl(shader_vs(
            "struct Light\n{\n    vec3 pos;\n};\nfloat twice(float x) { return x * 2.0; }"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "struct Light"));
        CHECK(has(o.vs, "float twice(float x) { return x * 2.0; }"));
        CHECK(where(o.vs, "float twice(") < where(o.vs, "VS_OUT main(VS_IN input)"));
    }

    TEST_CASE("declaration order: resources, then stage structs, then raw code, then main")
    {
        Out o = hlsl(shader("in vec3 aPos;\nuniform mat4 uM;\nuniform sampler2D uT;\nfloat h(float "
                            "x) { return x; }\n" +
                                std::string(VS_MAIN),
                            FS_MAIN));
        REQUIRE(o.ok);
        const std::size_t tex = where(o.vs, "Texture2D uT");
        const std::size_t cb = where(o.vs, "cbuffer");
        const std::size_t vin = where(o.vs, "struct VS_IN");
        const std::size_t raw = where(o.vs, "float h(float x)");
        const std::size_t mn = where(o.vs, "VS_OUT main(");

        CHECK(tex < cb);
        CHECK(cb < vin);
        CHECK(vin < raw);
        CHECK(raw < mn);
    }

    // ------------------------------------------------------------------ main() and function bodies

    TEST_CASE("the generated main is the only entry point: the user's main is unwrapped")
    {
        Out o = hlsl(shader("in vec3 aPos;\nvoid main() { position = vec4(aPos, 1.0); }",
                            "out vec4 color;\nvoid main() { color = vec4(1.0); }"));
        REQUIRE(o.ok);
        CHECK(count(o.vs, "main(") == 1);
        CHECK(count(o.fs, "main(") == 1);
        CHECK_FALSE(has(o.vs, "void main"));
        CHECK_FALSE(has(o.fs, "void main"));
    }

    TEST_CASE("the body of main keeps its nested blocks and stays balanced")
    {
        Out o = hlsl(shader("in vec3 aPos;\n"
                               "void main()\n{\n"
                               "    for (int i = 0; i < 3; ++i)\n    {\n"
                               "        if (aPos.x > 0.0) { position = vec4(aPos, 1.0); }\n"
                               "    }\n}",
                            FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "for (int i = 0; i < 3; ++i)"));
        CHECK(has(o.vs, "output.position = float4(input.aPos, 1.0);"));
        CHECK(count(o.vs, "{") == count(o.vs, "}"));
    }

    TEST_CASE("an early return in main returns the output struct")
    {
        Out o = hlsl(shader(VS_MAIN,
                            "out vec4 color;\nvoid main()\n{\n    if (gl_FragCoord.x < 1.0) { "
                            "return; }\n    color = vec4(1.0);\n}"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "{ return output; }"));
        CHECK_FALSE(has(o.fs, "return;"));
    }

    TEST_CASE("a return with a value inside a helper function is left alone")
    {
        Out o = hlsl(shader_fs("float twice(float x) { return x * 2.0; }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "float twice(float x) { return x * 2.0; }"));
    }

    TEST_CASE("GLSL type names are converted in bodies, helper functions and structs")
    {
        Out o = hlsl(
            shader(VS_MAIN,
                   "struct Light\n{\n    vec3 pos;\n    ivec2 id;\n};\n"
                   "float len2(vec2 v) { return dot(v, v); }\n"
                   "out vec4 color;\n"
                   "void main()\n{\n"
                   "    vec2 a = vec2(1.0);\n    ivec3 b = ivec3(1);\n    uvec2 c = uvec2(2u);\n"
                   "    bvec3 d = bvec3(true);\n    mat3 m = mat3(1.0);\n    color = vec4(a, 0.0, "
                   "1.0);\n}"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "float3 pos;"));
        CHECK(has(o.fs, "int2 id;"));
        CHECK(has(o.fs, "float len2(float2 v)"));
        CHECK(has(o.fs, "float2 a = ((float2)(1.0));"));
        CHECK(has(o.fs, "int3 b = ((int3)(1));"));
        CHECK(has(o.fs, "uint2 c = ((uint2)(2u));"));
        CHECK(has(o.fs, "bool3 d = ((bool3)(true));"));
        CHECK(has(o.fs, "float3x3 m = reas_m3(1.0);"));
        CHECK(has(o.fs, "float4(a, 0.0, 1.0)"));

        for (const char *glsl :
             {"vec2", "vec3", "vec4", "ivec2", "ivec3", "uvec2", "bvec3", "mat3"})
        {
            CAPTURE(glsl);
            CHECK_FALSE(has(o.fs, std::string(glsl) + " "));
            CHECK_FALSE(has(o.fs, std::string(glsl) + "("));
        }
    }

    TEST_CASE("a type name inside a longer identifier is not touched")
    {
        Out o = hlsl(shader(VS_MAIN, "void main() { float myvec4 = 1.0; float vec4x = 2.0; }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "float myvec4 = 1.0;"));
        CHECK(has(o.fs, "float vec4x = 2.0;"));
    }

    TEST_CASE("intrinsics are renamed as whole words only")
    {
        Out o = hlsl(shader(VS_MAIN,
                            "void main()\n{\n    float a = model(1.0);\n    float b = mod(5.0, "
                            "2.0);\n    float c = fmod(1.0, 2.0);\n    float d = mix2(1.0);\n}"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "model(1.0)"));
        CHECK(has(o.fs, "b = reas_mod(5.0, 2.0)"));
        CHECK(has(o.fs, "c = fmod(1.0, 2.0)"));
        CHECK_FALSE(has(o.fs, "ffmod"));
        CHECK(has(o.fs, "mix2(1.0)"));
    }

    // ------------------------------------------------------------------ texture sampling

    TEST_CASE("texture() becomes Sample() with the paired sampler state")
    {
        Out o = hlsl(shader(VS_MAIN,
                            "in vec2 vUV;\nout vec4 color;\nuniform sampler2D uTex;\n"
                            "void main() { color = texture(uTex, vUV); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "output.color = uTex.Sample(uTex_Smp, input.vUV);"));
        CHECK_FALSE(has(o.fs, "texture("));
    }

    TEST_CASE("texture(): nested parentheses in the coordinate argument")
    {
        Out o = hlsl(shader(VS_MAIN,
                            "in vec2 vUV;\nout vec4 color;\nuniform sampler2D uTex;\n"
                            "void main() { color = texture(uTex, vec2(vUV.x, 1.0 - vUV.y)); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "uTex.Sample(uTex_Smp, float2(input.vUV.x, 1.0 - input.vUV.y))"));
    }

    TEST_CASE("textureLod() becomes SampleLevel()")
    {
        Out o = hlsl(shader(VS_MAIN,
                            "in vec2 vUV;\nout vec4 color;\nuniform sampler2D uTex;\n"
                            "void main() { color = textureLod(uTex, vUV, 2.0); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "uTex.SampleLevel(uTex_Smp, input.vUV, 2.0)"));
    }

    TEST_CASE("texture() on an element of a sampler array")
    {
        Out o =
            hlsl(shader(VS_MAIN,
                        "in vec2 vUV;\nflat in int vI;\nout vec4 color;\nuniform sampler2D uT[4];\n"
                        "void main() { color = texture(uT[vI], vUV); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "uT[input.vI].Sample(uT_Smp, input.vUV)"));
    }

    TEST_CASE("other functions whose name merely ends in texture are untouched")
    {
        Out o =
            hlsl(shader(VS_MAIN, "out vec4 color;\nvoid main() { color = mytexture(1.0, 2.0); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "mytexture(1.0, 2.0)"));
    }

    TEST_CASE("a sampler array declares an array of textures and uses one register per element")
    {
        Out o = hlsl(shader_fs("uniform sampler2D uT[4];\nuniform sampler2D uAfter;"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "Texture2D uT[4] : register(t0);"));
        CHECK(has(o.fs, "SamplerState uT_Smp : register(s0);"));
        CHECK(has(o.fs, "Texture2D uAfter : register(t4);"));
        CHECK(has(o.fs, "SamplerState uAfter_Smp : register(s1);"));
    }

    // ------------------------------------------------------------------ matrices

    TEST_CASE("matrix * vector becomes mul()")
    {
        Out o = hlsl(shader(
            "in vec3 aPos;\nuniform mat4 uMVP;\nvoid main() { position = uMVP * vec4(aPos, 1.0); }",
            FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "output.position = mul(float4(input.aPos, 1.0), uMVP);"));
    }

    TEST_CASE("vector * matrix swaps the operands too")
    {
        Out o = hlsl(shader(
            "in vec3 aPos;\nuniform mat4 uM;\nvoid main() { position = vec4(aPos, 1.0) * uM; }",
            FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "output.position = mul(uM, float4(input.aPos, 1.0));"));
    }

    TEST_CASE("a chain of matrices nests mul() calls in evaluation order")
    {
        Out o = hlsl(shader("in vec3 aPos;\nuniform mat4 uA;\nuniform mat4 uB;\nuniform mat4 uC;\n"
                            "void main() { position = uA * uB * uC * vec4(aPos, 1.0); }",
                            FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "output.position = mul(float4(input.aPos, 1.0), mul(uC, mul(uB, uA)));"));
    }

    TEST_CASE("matrix * matrix is mul() too, never a component-wise product")
    {
        Out o = hlsl(shader("uniform mat4 uA;\nuniform mat4 uB;\nout mat4 vM;\nvoid main() { vM = "
                            "uA * uB; position = vec4(0.0); }",
                            FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "output.vM = mul(uB, uA);"));
    }

    TEST_CASE("fields of a uniform block are matrices as well, and the instance prefix goes away")
    {
        Out o = hlsl(
            shader("in vec3 aPos;\nuniform block Camera cam\n{\n    mat4 view;\n    mat4 proj;\n}\n"
                   "void main() { position = cam.proj * cam.view * vec4(aPos, 1.0); }",
                   FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "output.position = mul(float4(input.aPos, 1.0), mul(view, proj));"));
        CHECK_FALSE(has(o.vs, "cam."));
    }

    TEST_CASE("local matrices and matrix parameters are recognised")
    {
        Out o = hlsl(
            shader("in vec3 aPos;\nuniform vec4 uV;\n"
                   "vec4 apply(mat4 m, vec4 v) { return m * v; }\n"
                   "void main()\n{\n    mat4 local = mat4(1.0);\n    position = local * uV;\n}",
                   FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "return mul(v, m);"));
        CHECK(has(o.vs, "output.position = mul(uV, local);"));
    }

    TEST_CASE("a matrix constructor on either side counts as a matrix")
    {
        Out o =
            hlsl(shader("uniform vec4 uV;\nvoid main() { position = mat4(2.0) * uV; }", FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "mul(uV, reas_m4(2.0))"));
    }

    TEST_CASE("products that involve no matrix stay plain multiplications")
    {
        Out o = hlsl(shader(
            "in vec3 aPos;\nuniform float uScale;\n"
            "void main() { position = vec4(aPos * uScale * 2.0, 1.0); float a = 3.0 * 4.0; }",
            FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "float4(input.aPos * uScale * 2.0, 1.0)"));
        CHECK(has(o.vs, "float a = 3.0 * 4.0;"));
        CHECK_FALSE(has(o.vs, "mul("));
    }

    TEST_CASE("a scalar times a matrix may use mul and a product inside an argument is found")
    {
        Out o = hlsl(shader("in vec3 aPos;\nuniform mat4 uM;\nuniform float uK;\n"
                            "void main() { position = uM * vec4(aPos * uK, 1.0); }",
                            FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "mul(float4(input.aPos * uK, 1.0), uM)"));
    }

    TEST_CASE("no stray helper markers are left behind")
    {
        Out o = hlsl(shader(
            "uniform mat4 uA;\nuniform mat4 uB;\nvoid main() { position = uA * uB * vec4(1.0); }",
            FS_MAIN));
        REQUIRE(o.ok);
        CHECK_FALSE(has(o.vs, "__REAS"));
    }

    // ------------------------------------------------------------------ varyings and semantics

    TEST_CASE("flat varyings use nointerpolation")
    {
        Out o = hlsl(shader("flat out int vId;\nout float vPlain;\n" + std::string(VS_MAIN),
                            "flat in int vId;\nin float vPlain;\n" + std::string(FS_MAIN)));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "nointerpolation int vId : TEXCOORD0;"));
        CHECK(has(o.vs, "float vPlain : TEXCOORD1;"));
        CHECK_FALSE(has(o.vs, "nointerpolation float"));
        CHECK(has(o.fs, "nointerpolation int vId : TEXCOORD0;"));
        CHECK(has(o.fs, "float vPlain : TEXCOORD1;"));
    }

    TEST_CASE("vertex output semantics start at 0, whatever the inputs")
    {
        Out o = hlsl(shader("in vec3 aPos;\nin vec2 aUV;\nout vec2 vUV;\nout vec3 vN;\n" +
                                std::string(VS_MAIN),
                            FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "float3 aPos : TEXCOORD0;"));
        CHECK(has(o.vs, "float2 aUV : TEXCOORD1;"));
        CHECK(has(o.vs, "float2 vUV : TEXCOORD0;"));
        CHECK(has(o.vs, "float3 vN : TEXCOORD1;"));
    }

    TEST_CASE("pixel inputs take the semantic of the vertex output with the same name")
    {
        Out o = hlsl(shader("out vec3 vA;\nout vec2 vB;\nout vec4 vC;\n" + std::string(VS_MAIN),
                            "in vec4 vC;\nin vec3 vA;\n" + std::string(FS_MAIN)));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "float4 vC : TEXCOORD2;"));
        CHECK(has(o.fs, "float3 vA : TEXCOORD0;"));
    }

    TEST_CASE("a matrix varying skips the semantic indices it occupies")
    {
        Out o = hlsl(shader("out mat4 vM;\nout vec2 vUV;\n" + std::string(VS_MAIN),
                            "in vec2 vUV;\nin mat4 vM;\n" + std::string(FS_MAIN)));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "float4x4 vM : TEXCOORD0;"));
        CHECK(has(o.vs, "float2 vUV : TEXCOORD4;"));
        CHECK(has(o.fs, "float2 vUV : TEXCOORD4;"));
        CHECK(has(o.fs, "float4x4 vM : TEXCOORD0;"));
    }

    TEST_CASE("a matrix vertex input skips the semantic indices it occupies")
    {
        Out o = hlsl(shader_vs("in mat4 aInstance;\nin vec3 aPos;"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "float4x4 aInstance : TEXCOORD0;"));
        CHECK(has(o.vs, "float3 aPos : TEXCOORD4;"));
    }

    TEST_CASE("arrays keep their size in cbuffers and in the stage structs")
    {
        Out o = hlsl(shader("in vec3 aJoint[2];\nout vec3 vJoint[2];\nuniform vec4 uBig[4];\n" +
                                std::string(VS_MAIN),
                            FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "float4 uBig[4];"));
        CHECK(has(o.vs, "float3 aJoint[2] : TEXCOORD0;"));
        CHECK(has(o.vs, "float3 vJoint[2] : TEXCOORD0;"));
    }

    TEST_CASE(
        "only vertex outputs are written through output., only inputs are read through input.")
    {
        Out o = hlsl(shader("in vec3 aPos;\nin vec2 aUV;\nout vec2 vUV;\n"
                            "void main() { vUV = aUV * 2.0; position = vec4(aPos, 1.0); }",
                            FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "output.vUV = input.aUV * 2.0;"));
    }

    TEST_CASE("a name that merely contains an input name is not rewritten")
    {
        Out o = hlsl(shader("in vec3 aPos;\nvoid main() { vec3 aPosition = aPos; position = "
                            "vec4(aPosition, 1.0); }",
                            FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "float3 aPosition = input.aPos;"));
        CHECK(has(o.vs, "float4(aPosition, 1.0)"));
        CHECK_FALSE(has(o.vs, "input.aPosition"));
    }

    TEST_CASE("a member access with the same name as an input is not an input")
    {
        Out o = hlsl(shader("in vec3 aPos;\nuniform block B b\n{\n    vec4 aPos2;\n}\nvoid main() "
                            "{ position = vec4(aPos, 1.0) + vec4(0.0); }",
                            FS_MAIN));
        REQUIRE(o.ok);
        CHECK_FALSE(has(o.vs, "input.input"));
    }

    // ------------------------------------------------------------------ pixel outputs

    TEST_CASE("color follows an explicit out with another name")
    {
        Out o = hlsl(shader(VS_MAIN, "out vec4 fragColor;\nvoid main() { color = vec4(1.0); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "float4 fragColor : SV_Target;"));
        CHECK(has(o.fs, "output.fragColor = ((float4)(1.0));"));
        CHECK_FALSE(has(o.fs, "output.color"));
    }

    TEST_CASE("writing the explicit out directly")
    {
        Out o =
            hlsl(shader(VS_MAIN, "out vec4 fragColor;\nvoid main() { fragColor = vec4(1.0); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "output.fragColor = ((float4)(1.0));"));
        CHECK_FALSE(has(o.fs, "output.output"));
    }

    TEST_CASE("several outs are SV_Target, SV_Target1, SV_Target2")
    {
        Out o = hlsl(
            shader(VS_MAIN,
                   "out vec4 albedo;\nout vec4 normal;\nout vec4 material;\n"
                   "void main() { color = vec4(1.0); normal = vec4(0.5); material = vec4(0.0); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "float4 albedo : SV_Target;"));
        CHECK(has(o.fs, "float4 normal : SV_Target1;"));
        CHECK(has(o.fs, "float4 material : SV_Target2;"));
        CHECK(has(o.fs, "output.albedo = ((float4)(1.0));"));
        CHECK(has(o.fs, "output.normal = ((float4)(0.5));"));
        CHECK(has(o.fs, "output.material = ((float4)(0.0));"));
    }

    TEST_CASE("a depth member exists only when gl_FragDepth is written")
    {
        Out none = hlsl(shader(VS_MAIN, "void main() { }"));
        Out some = hlsl(shader(VS_MAIN, "void main() { gl_FragDepth = 0.5; }"));
        REQUIRE(none.ok);
        REQUIRE(some.ok);
        CHECK_FALSE(has(none.fs, "SV_Depth"));
        CHECK(has(some.fs, "float depth : SV_Depth;"));
    }

    // ------------------------------------------------------------------ integer textures

    TEST_CASE("integer samplers become typed textures")
    {
        Out o = hlsl(shader_fs("uniform usampler2D uIds;\nuniform isampler2D uSigned;"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "Texture2D<uint4> uIds : register(t0);"));
        CHECK(has(o.fs, "Texture2D<int4> uSigned : register(t1);"));
        CHECK_FALSE(has(o.fs, "cbuffer"));
    }

    TEST_CASE("shipped example shaders translate")
    {
        reas_result_t b = reas_translate_file(data_path("basic.reas").c_str(), REAS_TARGET_HLSL);
        CHECK(b.ok);
        reas_result_free(&b);

        reas_result_t f = reas_translate_file(data_path("full.reas").c_str(), REAS_TARGET_HLSL);
        REQUIRE(f.ok);
        const std::string vs = str(f.vertex.source);
        const std::string fs = str(f.fragment.source);

        CHECK(has(vs, "cbuffer Camera : register(b0) {"));
        CHECK(has(vs, "float4x4 view;"));
        CHECK(has(vs, "SV_VertexID"));
        CHECK(has(vs, "SV_InstanceID"));
        CHECK(has(vs, "return lerp(x, frac(x * uTime), 0.5);"));
        CHECK(has(fs, "Texture2D uAlbedo : register(t0);"));
        reas_result_free(&f);
    }

    TEST_CASE("an empty stage still translates")
    {
        Out o = hlsl("shader E { vertex { } fragment { } }");
        CHECK(o.ok);
        CHECK(has(o.vs, "VS_OUT main(VS_IN input)"));
    }
}
