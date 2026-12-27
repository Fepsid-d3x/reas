// REGRESSIONS
//
// Each test case here reproduces a defect that was found in REAS and has been fixed. Most were
// confirmed by feeding the generated GLSL / HLSL to glslangValidator. The comment above a case says
// what used to go wrong.
#include "test_common.hpp"

using namespace reas_test;

namespace
{

// Index n of the "TEXCOORDn" semantic attached to a member called `name`; -1 if not found.
int semantic_of(const std::string &src, const std::string &name, std::size_t from = 0)
{
    const std::string needle = " " + name + " : TEXCOORD";
    const std::size_t at = src.find(needle, from);
    if (at == std::string::npos)
        return -1;
    return std::atoi(src.c_str() + at + needle.size());
}

} // namespace

TEST_SUITE("regressions")
{
    // ---------------------------------------------------------------- alias shadowing

    TEST_CASE("GL33: a local variable named `color` shadows the color alias")
    {
        // `vec4 color = ...` matched the assignment alias and became `vec4 outColor = ...`, while
        // later reads of `color.rgb` stayed untouched: "'color' : undeclared identifier".
        Out o = gl33(shader(VS_MAIN,
                            "void main() {\n"
                            "    vec4 color = vec4(1.0);\n"
                            "    outColor = vec4(color.rgb * 0.5, color.a);\n"
                            "}"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "vec4 color = vec4(1.0);"));
        CHECK_FALSE(has(o.fs, "vec4 outColor = vec4(1.0);"));
    }

    TEST_CASE("Vulkan: a local variable named `color` shadows the color alias")
    {
        Out o = vulkan(shader(VS_MAIN,
                              "void main() {\n"
                              "    vec4 color = vec4(1.0);\n"
                              "    outColor = color;\n"
                              "}"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "vec4 color = vec4(1.0);"));
    }

    TEST_CASE("HLSL: a local variable named `color` is not turned into output.color")
    {
        Out o = hlsl(shader(VS_MAIN,
                            "void main() {\n"
                            "    vec4 color = vec4(1.0);\n"
                            "    outColor = color;\n"
                            "}"));
        REQUIRE(o.ok);
        CHECK_FALSE(has(o.fs, "float4 output."));
        CHECK(has(o.fs, "float4 color = "));
    }

    TEST_CASE("GL33: `else color = ...` is still an alias assignment")
    {
        Out o = gl33(shader(VS_MAIN,
                            "void main() {\n"
                            "    if (true) color = vec4(1.0);\n"
                            "    else color = vec4(0.0);\n"
                            "}"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "else outColor = vec4(0.0);"));
    }

    // ---------------------------------------------------------------- fragment output

    TEST_CASE("GL33: color = ... without any out declaration still declares the output")
    {
        // `color` is rewritten to `outColor`, but `outColor` is never declared: glslang reports
        // "'outColor' : undeclared identifier".
        Out o = gl33(shader(VS_MAIN, "void main() { color = vec4(1.0); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "outColor = vec4(1.0);"));
        CHECK(has(o.fs, "out vec4 outColor;"));
    }

    TEST_CASE("Vulkan: color = ... without any out declaration still declares the output")
    {
        Out o = vulkan(shader(VS_MAIN, "void main() { color = vec4(1.0); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "outColor = vec4(1.0);"));
        CHECK(has(o.fs, "layout(location = 0) out vec4 outColor;"));
    }

    TEST_CASE("HLSL: color alias follows an explicit out of another name")
    {
        // PS_OUT gets a member called fragColor, but the body writes output.color.
        Out o = hlsl(shader(VS_MAIN, "out vec4 fragColor;\nvoid main() { color = vec4(1.0); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "float4 fragColor : SV_Target"));
        CHECK(has(o.fs, "output.fragColor = "));
    }

    TEST_CASE("HLSL: the second and later render targets use SV_Target1, SV_Target2, ...")
    {
        Out o = hlsl(shader(VS_MAIN, "out vec4 albedo;\nout vec4 normal;\nvoid main() { }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "albedo : SV_Target;"));
        CHECK(has(o.fs, "normal : SV_Target1;"));
    }

    // ---------------------------------------------------------------- HLSL function bodies

    TEST_CASE("HLSL: the user's void main() is not nested inside the generated main")
    {
        Out o = hlsl(shader("in vec3 aPos;\nvoid main() { position = vec4(aPos, 1.0); }",
                            "out vec4 color;\nvoid main() { color = vec4(1.0); }"));
        REQUIRE(o.ok);
        CHECK(count(o.vs, "main(") == 1);
        CHECK(count(o.fs, "main(") == 1);
    }

    TEST_CASE("HLSL: vertex-to-pixel semantics line up")
    {
        // VS_OUT numbers its TEXCOORDs after the vertex inputs, PS_IN starts at 0.
        Out o = hlsl(shader("in vec3 aPos;\nin vec2 aUV;\nout vec2 vUV;\n" + std::string(VS_MAIN),
                            "in vec2 vUV;\n" + std::string(FS_MAIN)));
        REQUIRE(o.ok);

        const std::size_t out = where(o.vs, "struct VS_OUT");
        REQUIRE(out != std::string::npos);
        const int from_vs = semantic_of(o.vs, "vUV", out);
        const int from_ps = semantic_of(o.fs, "vUV");
        REQUIRE(from_vs >= 0);
        REQUIRE(from_ps >= 0);
        CHECK(from_vs == from_ps);
    }

    TEST_CASE("HLSL: GLSL types and texture() are converted in function bodies")
    {
        Out o = hlsl(shader(VS_MAIN,
                            "in vec2 vUV;\nout vec4 color;\nuniform sampler2D uTex;\n"
                            "void main() { color = texture(uTex, vUV) * vec4(1.0); }"));
        REQUIRE(o.ok);
        CHECK_FALSE(has(o.fs, "vec4("));
        CHECK_FALSE(has(o.fs, "texture("));
        CHECK(has(o.fs, "uTex.Sample(uTex_Smp"));
    }

    TEST_CASE("HLSL: uniform arrays keep their size")
    {
        Out o = hlsl(shader_vs("uniform vec4 uBig[4];"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "float4 uBig[4];"));
    }

    TEST_CASE("HLSL: unsigned and boolean vectors get HLSL names")
    {
        CHECK(std::string(reas_glsl_type_to_hlsl("uvec2")) == "uint2");
        CHECK(std::string(reas_glsl_type_to_hlsl("uvec3")) == "uint3");
        CHECK(std::string(reas_glsl_type_to_hlsl("uvec4")) == "uint4");
        CHECK(std::string(reas_glsl_type_to_hlsl("bvec2")) == "bool2");
    }

    // ---------------------------------------------------------------- GL33 sampler arrays

    TEST_CASE("GL33: the sampler array helper never indexes past the declared size")
    {
        // The helper used to have 16 cases whatever the array size; for sampler2D[4] glslang
        // reported "array index out of range '4'".
        Out o = gl33(shader_fs(
            "in vec2 vUV;\nflat in int vI;\nout vec4 color;\nuniform sampler2D uTexArr[4];\n"
            "void main() { color = texture(uTexArr[vI], vUV); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "sample_uTexArr(vI, vUV)"));
        CHECK(has(o.fs, "case 3: return texture(uTexArr[3], uv);"));
        CHECK_FALSE(has(o.fs, "case 4:"));
        CHECK_FALSE(has(o.fs, "texture(uTexArr[4]"));
    }

    // ---------------------------------------------------------------- Vulkan bindings

    TEST_CASE("Vulkan: a scalar pinned with uniform(set=...) is declared once")
    {
        // It appears both in the push constant block and in its own UBO; glslang reports
        // "nameless block contains a member that already has a name at global scope".
        Out o = vulkan(shader_vs("uniform(set = 5, binding = 2) vec4 uPinnedVec;"));
        REQUIRE(o.ok);
        CHECK(count(o.vs, "vec4 uPinnedVec;") == 1);
    }

    TEST_CASE("Vulkan: integer samplers are samplers, not push constants")
    {
        // reas_is_sampler_type() only looks for the "sampler" prefix, so usampler2D and isampler2D
        // are budgeted as 16-byte push constants.
        Out o = vulkan(shader_fs("uniform usampler2D uIds;\nuniform isampler2D uSigned;"));
        REQUIRE(o.ok);
        CHECK_FALSE(has(o.fs, "push_constant"));
        CHECK(has(o.fs, "uniform usampler2D uIds;"));
        CHECK(has(o.fs, "uniform isampler2D uSigned;"));
        CHECK(has(o.fs, "layout(set = 0, binding = 0) uniform usampler2D uIds;"));
    }

    // ---------------------------------------------------------------- locations

    TEST_CASE("GL33: a mat4 vertex input occupies four locations")
    {
        Out o = gl33(shader_vs("in mat4 aInstance;\nin vec3 aPos;"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(location = 0) in mat4 aInstance;"));
        CHECK(has(o.vs, "layout(location = 4) in vec3 aPos;"));
    }

    TEST_CASE("Vulkan: a mat4 vertex input occupies four locations")
    {
        Out o = vulkan(shader_vs("in mat4 aInstance;\nin vec3 aPos;"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(location = 0) in mat4 aInstance;"));
        CHECK(has(o.vs, "layout(location = 4) in vec3 aPos;"));
    }

    // ---------------------------------------------------------------- comments

    TEST_CASE("a block comment inside a stage body is copied verbatim")
    {
        // The closing asterisk used to be written twice: "/* note **/".
        const std::string src = shader("void main() { /* note */ position = vec4(0.0); }", FS_MAIN);

        for (int t = 0; t < 3; ++t)
        {
            Out o = translate(src, static_cast<reas_target_t>(t));
            REQUIRE(o.ok);
            CHECK(has(o.vs, "/* note */"));
            CHECK_FALSE(has(o.vs, "**/"));
        }
    }

    TEST_CASE("a comment after a declaration does not corrupt the output")
    {
        // The comment stays glued to the line, so the generated code gets "aPos;;" (GLSL:
        // "extraneous semicolon") and, in HLSL, "float3 aPos; : TEXCOORD0;".
        const std::string src =
            shader_vs("in vec3 aPos; // position\nuniform mat4 uMVP; // matrix");

        Out g = gl33(src);
        Out v = vulkan(src);
        Out h = hlsl(src);
        REQUIRE(g.ok);
        REQUIRE(v.ok);
        REQUIRE(h.ok);

        CHECK_FALSE(has(g.vs, ";;"));
        CHECK_FALSE(has(v.vs, ";;"));
        CHECK_FALSE(has(h.vs, ";;"));
        CHECK(has(h.vs, "float3 aPos : TEXCOORD0;"));
    }

    TEST_CASE("a comment line inside a uniform block does not swallow the next field")
    {
        const std::string block =
            "uniform block Camera\n{\n    // the view matrix\n    mat4 view;\n    mat4 proj;\n}";

        Out g = gl33(shader_vs(block));
        REQUIRE(g.ok);
        CHECK(has(g.vs, "mat4 view;"));
        CHECK(has(g.vs, "mat4 proj;"));

        Ast a(shader_vs(block));
        REQUIRE(a.ast.vertex.ubo_count == 1);
        CHECK(a.ast.vertex.ubos[0].field_count == 2);
    }
}

TEST_SUITE("regressions")
{
    TEST_CASE("several declarations on one line are all kept")
    {
        Out o = hlsl(shader("uniform float a; uniform float b, c;\nvoid main() { position = vec4(a + b + c); }",
                            FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "float a;\n    float b;\n    float c;"));
    }

    TEST_CASE("Vulkan push constants are budgeted by their real std430 offsets")
    {
        std::string decl;
        for (int i = 0; i < 6; ++i)
            decl += "uniform float a" + std::to_string(i) + ";\nuniform vec4 b" + std::to_string(i) + ";\n";
        Out o = vulkan(shader(decl + "void main() { position = vec4(0.0); }", FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "_U_b4_Block")); // would start at byte 144
    }

    TEST_CASE("HLSL: pixel inputs list every vertex output, in the same order")
    {
        Out o = hlsl(shader("out vec2 vA;\nout vec3 vB;\nvoid main() { position = vec4(0.0); }",
                            "in vec3 vB;\nvoid main() { color = vec4(vB, 1.0); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "float2 vA : TEXCOORD0;\n    float3 vB : TEXCOORD1;"));
    }

    TEST_CASE("HLSL: cbuffer members keep their std140 offsets")
    {
        Out o = hlsl(shader("uniform block B b\n{\n    float x;\n    vec2 y;\n}\n"
                            "void main() { position = vec4(b.x, b.y, 1.0); }",
                            FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "float2 y : packoffset(c0.z);"));
    }

    TEST_CASE("a uniform block without a name is an error, not a crash")
    {
        Out o = vulkan(shader("uniform block\nvoid main() { position = vec4(0.0); }", FS_MAIN));
        CHECK_FALSE(o.ok);
    }
}
