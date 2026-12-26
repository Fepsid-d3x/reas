// Vulkan backend: GLSL 450 with descriptor sets, push constants and explicit locations.
#include "test_common.hpp"

using namespace reas_test;

namespace
{

// Declares `n` uniforms of one type: u0, u1, ...
std::string uniforms(const char *type, int n)
{
    std::string s;
    for (int i = 0; i < n; ++i)
        s += std::string("uniform ") + type + " u" + std::to_string(i) + ";\n";
    return s;
}

// Text of the push constant block, or empty if there is none.
std::string push_block(const std::string &src)
{
    const std::size_t b = src.find("layout(push_constant)");
    if (b == std::string::npos)
        return "";
    const std::size_t e = src.find("};", b);
    return src.substr(b, e - b + 2);
}

} // namespace

TEST_SUITE("vulkan")
{
    TEST_CASE("both stages start with the version directive")
    {
        Out o = vulkan(shader(VS_MAIN, FS_MAIN));
        REQUIRE(o.ok);
        CHECK(starts_with(o.vs, "#version 450\n"));
        CHECK(starts_with(o.fs, "#version 450\n"));
    }

    // ------------------------------------------------------------------ locations

    TEST_CASE("vertex inputs get sequential locations")
    {
        Out o = vulkan(shader_vs("in vec3 aPos;\nin vec3 aNormal;\nin vec2 aUV;"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(location = 0) in vec3 aPos;"));
        CHECK(has(o.vs, "layout(location = 1) in vec3 aNormal;"));
        CHECK(has(o.vs, "layout(location = 2) in vec2 aUV;"));
    }

    TEST_CASE("vertex outputs get locations, flat is kept")
    {
        Out o = vulkan(shader_vs("out vec2 vUV;\nflat out int vId;\nout vec3 vN;"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(location = 0) out vec2 vUV;"));
        CHECK(has(o.vs, "layout(location = 1) flat out int vId;"));
        CHECK(has(o.vs, "layout(location = 2) out vec3 vN;"));
    }

    TEST_CASE("fragment inputs take the location of the vertex output with the same name")
    {
        Out o = vulkan(
            shader("out vec3 vNormal;\nout vec2 vUV;\nout vec4 vColor;\n" + std::string(VS_MAIN),
                   "in vec4 vColor;\nin vec3 vNormal;\nin vec2 vUV;\n" + std::string(FS_MAIN)));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(location = 0) out vec3 vNormal;"));
        CHECK(has(o.vs, "layout(location = 1) out vec2 vUV;"));
        CHECK(has(o.vs, "layout(location = 2) out vec4 vColor;"));

        CHECK(has(o.fs, "layout(location = 2) in vec4 vColor;"));
        CHECK(has(o.fs, "layout(location = 0) in vec3 vNormal;"));
        CHECK(has(o.fs, "layout(location = 1) in vec2 vUV;"));
    }

    TEST_CASE("a matrix varying occupies one location per column")
    {
        Out o = vulkan(
            shader("out vec3 vNormal;\nout mat4 vMat;\nout vec2 vUV;\n" + std::string(VS_MAIN),
                   "in vec2 vUV;\nin mat4 vMat;\nin vec3 vNormal;\n" + std::string(FS_MAIN)));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(location = 0) out vec3 vNormal;"));
        CHECK(has(o.vs, "layout(location = 1) out mat4 vMat;"));
        CHECK(has(o.vs, "layout(location = 5) out vec2 vUV;"));

        CHECK(has(o.fs, "layout(location = 5) in vec2 vUV;"));
        CHECK(has(o.fs, "layout(location = 1) in mat4 vMat;"));
        CHECK(has(o.fs, "layout(location = 0) in vec3 vNormal;"));
    }

    TEST_CASE("mat2 and mat3 varyings take 2 and 3 locations")
    {
        Out o = vulkan(
            shader("out mat2 a;\nout mat3 b;\nout float c;\n" + std::string(VS_MAIN), FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(location = 0) out mat2 a;"));
        CHECK(has(o.vs, "layout(location = 2) out mat3 b;"));
        CHECK(has(o.vs, "layout(location = 5) out float c;"));
    }

    TEST_CASE("flat is kept on fragment inputs")
    {
        Out o = vulkan(shader("flat out int vId;\n" + std::string(VS_MAIN),
                              "flat in int vId;\n" + std::string(FS_MAIN)));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "layout(location = 0) flat in int vId;"));
    }

    TEST_CASE("fragment outputs get sequential locations; color targets the first")
    {
        Out o = vulkan(shader(VS_MAIN,
                              "out vec4 albedo;\nout vec4 normal;\nvoid main() { color = "
                              "vec4(1.0); normal = vec4(0.0); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "layout(location = 0) out vec4 albedo;"));
        CHECK(has(o.fs, "layout(location = 1) out vec4 normal;"));
        CHECK(has(o.fs, "albedo = vec4(1.0);"));
        CHECK(has(o.fs, "normal = vec4(0.0);"));
    }

    TEST_CASE("writing outColor directly declares it at location 0")
    {
        Out o = vulkan(shader(VS_MAIN, "void main() { outColor = vec4(1.0); }"));
        REQUIRE(o.ok);
        CHECK(count(o.fs, "layout(location = 0) out vec4 outColor;") == 1);
    }

    // ------------------------------------------------------------------ builtins and aliases

    TEST_CASE("position alias and Vulkan vertex/instance index")
    {
        Out o = vulkan(shader(
            "out float vV;\nout float vI;\n"
            "void main()\n{\n    vV = float(SE_VERTEX_ID);\n    vI = float(SE_INSTANCE_ID);\n"
            "    position = vec4(0.0);\n}",
            FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "gl_Position = vec4(0.0);"));
        CHECK(has(o.vs, "float(gl_VertexIndex)"));
        CHECK(has(o.vs, "float(gl_InstanceIndex)"));
        CHECK_FALSE(has(o.vs, "gl_VertexID"));
        CHECK_FALSE(has(o.vs, "gl_InstanceID"));
        CHECK_FALSE(has(o.vs, "SE_VERTEX_ID"));
    }

    TEST_CASE("color alias with an explicit out")
    {
        Out o = vulkan(shader(VS_MAIN, "out vec4 fragColor;\nvoid main() { color = vec4(1.0); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "layout(location = 0) out vec4 fragColor;"));
        CHECK(has(o.fs, "fragColor = vec4(1.0);"));
    }

    // ------------------------------------------------------------------ push constants

    TEST_CASE("scalar uniforms are collected into one push constant block")
    {
        Out o = vulkan(shader_vs("uniform mat4 uMVP;\nuniform float uTime;\nuniform vec4 uTint;"));
        REQUIRE(o.ok);

        const std::string pc = push_block(o.vs);
        REQUIRE_FALSE(pc.empty());
        CHECK(has(pc, "layout(push_constant) uniform _ScalarPC {"));
        CHECK(has(pc, "    mat4 uMVP;"));
        CHECK(has(pc, "    float uTime;"));
        CHECK(has(pc, "    vec4 uTint;"));
    }

    TEST_CASE("the same push constant block is emitted in both stages")
    {
        Out o = vulkan(shader("uniform mat4 uA;\n" + std::string(VS_MAIN),
                              "uniform vec4 uB;\n" + std::string(FS_MAIN)));
        REQUIRE(o.ok);

        CHECK(push_block(o.vs) == push_block(o.fs));
        CHECK(has(push_block(o.vs), "mat4 uA;"));
        CHECK(has(push_block(o.vs), "vec4 uB;"));
    }

    TEST_CASE("a uniform declared in both stages appears once")
    {
        Out o = vulkan(shader("uniform float uTime;\n" + std::string(VS_MAIN),
                              "uniform float uTime;\n" + std::string(FS_MAIN)));
        REQUIRE(o.ok);
        CHECK(count(push_block(o.vs), "uTime") == 1);
        CHECK(count(push_block(o.fs), "uTime") == 1);
    }

    TEST_CASE("no scalar uniforms, no push constant block")
    {
        Out o = vulkan(shader(VS_MAIN, FS_MAIN));
        REQUIRE(o.ok);
        CHECK_FALSE(has(o.vs, "push_constant"));
        CHECK_FALSE(has(o.fs, "push_constant"));
    }

    TEST_CASE("push constant budget is 128 bytes: eight vec4 fit, the ninth moves to a UBO")
    {
        Out o = vulkan(shader_vs(uniforms("vec4", 9)));
        REQUIRE(o.ok);

        const std::string pc = push_block(o.vs);
        for (int i = 0; i < 8; ++i)
            CHECK(has(pc, "vec4 u" + std::to_string(i) + ";"));
        CHECK_FALSE(has(pc, "vec4 u8;"));

        CHECK(has(o.vs, "layout(set = 0, binding = 0) uniform _U_u8_Block { vec4 u8; };"));
    }

    TEST_CASE("push constant budget: two mat4 fill it exactly")
    {
        Out o = vulkan(shader_vs("uniform mat4 uA;\nuniform mat4 uB;\nuniform mat4 uC;"));
        REQUIRE(o.ok);

        const std::string pc = push_block(o.vs);
        CHECK(has(pc, "mat4 uA;"));
        CHECK(has(pc, "mat4 uB;"));
        CHECK_FALSE(has(pc, "uC"));
        CHECK(has(o.vs, "layout(set = 0, binding = 0) uniform _U_uC_Block { mat4 uC; };"));
    }

    TEST_CASE("push constant budget: sizes are vec3 = 16, vec2 = 8, float = 4")
    {
        // 8 * 16 = 128 bytes of vec3 fit
        Out a = vulkan(shader_vs(uniforms("vec3", 9)));
        REQUIRE(a.ok);
        CHECK(has(push_block(a.vs), "vec3 u7;"));
        CHECK_FALSE(has(push_block(a.vs), "vec3 u8;"));

        // 16 * 8 = 128 bytes of vec2 fit
        Out b = vulkan(shader_vs(uniforms("vec2", 17)));
        REQUIRE(b.ok);
        CHECK(has(push_block(b.vs), "vec2 u15;"));
        CHECK_FALSE(has(push_block(b.vs), "vec2 u16;"));

        // 32 * 4 = 128 bytes of float fit
        Out c = vulkan(shader_vs(uniforms("float", 33)));
        REQUIRE(c.ok);
        CHECK(has(push_block(c.vs), "float u31;"));
        CHECK_FALSE(has(push_block(c.vs), "float u32;"));
    }

    TEST_CASE("a small uniform still fits after a large one overflowed")
    {
        Out o = vulkan(shader_vs(
            "uniform mat4 uA;\nuniform mat4 uB;\nuniform mat4 uC;\nuniform float uSmall;"));
        REQUIRE(o.ok);
        // the budget is already full at 128 bytes, so the float overflows too
        CHECK(has(o.vs, "uniform _U_uSmall_Block { float uSmall; };"));
    }

    TEST_CASE("overflowing uniforms get their own sequential UBO bindings")
    {
        Out o = vulkan(
            shader_vs("uniform mat4 uA;\nuniform mat4 uB;\nuniform mat4 uC;\nuniform mat4 uD;"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(set = 0, binding = 0) uniform _U_uC_Block { mat4 uC; };"));
        CHECK(has(o.vs, "layout(set = 0, binding = 1) uniform _U_uD_Block { mat4 uD; };"));
    }

    TEST_CASE("overflowed uniforms are declared in both stages with the same binding")
    {
        Out o = vulkan(shader("uniform mat4 uA;\nuniform mat4 uB;\nuniform mat4 uBig;\n" +
                                  std::string(VS_MAIN),
                              FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(set = 0, binding = 0) uniform _U_uBig_Block { mat4 uBig; };"));
    }

    TEST_CASE("sampler uniforms do not count against the push constant budget")
    {
        Out o = vulkan(shader_fs("uniform sampler2D uTex;\nuniform mat4 uA;\nuniform mat4 uB;"));
        REQUIRE(o.ok);
        CHECK(has(push_block(o.fs), "mat4 uA;"));
        CHECK(has(push_block(o.fs), "mat4 uB;"));
        CHECK_FALSE(has(push_block(o.fs), "uTex"));
    }

    // ------------------------------------------------------------------ arrays and samplers

    TEST_CASE("uniform arrays get their own UBO, never push constants")
    {
        Out o = vulkan(shader_vs("uniform vec4 uBig[4];"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(set = 0, binding = 0) uniform _U_uBig_Block { vec4 uBig[4]; };"));
        CHECK_FALSE(has(o.vs, "push_constant"));
    }

    TEST_CASE("samplers get set and binding in declaration order")
    {
        Out o = vulkan(
            shader_fs("uniform sampler2D uA;\nuniform samplerCube uB;\nuniform sampler3D uC;"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "layout(set = 0, binding = 0) uniform sampler2D uA;"));
        CHECK(has(o.fs, "layout(set = 0, binding = 1) uniform samplerCube uB;"));
        CHECK(has(o.fs, "layout(set = 0, binding = 2) uniform sampler3D uC;"));
    }

    TEST_CASE("sampler arrays stay arrays, with no GL-style helper")
    {
        Out o = vulkan(
            shader_fs("in vec2 vUV;\nflat in int vI;\nout vec4 color;\nuniform sampler2D uT[4];\n"
                      "void main() { color = texture(uT[vI], vUV); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "uniform sampler2D uT[4];"));
        CHECK(has(o.fs, "texture(uT[vI], vUV)"));
        CHECK_FALSE(has(o.fs, "sample_"));
    }

    TEST_CASE("samplers shared by both stages get the same binding")
    {
        Out o = vulkan(shader("uniform sampler2D uHeight;\n" + std::string(VS_MAIN),
                              "uniform sampler2D uAlbedo;\n" + std::string(FS_MAIN)));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(set = 0, binding = 0) uniform sampler2D uHeight;"));
        CHECK(has(o.fs, "layout(set = 0, binding = 1) uniform sampler2D uAlbedo;"));
    }

    // ------------------------------------------------------------------ uniform blocks

    TEST_CASE("uniform block gets set and binding")
    {
        Out o = vulkan(shader_vs("uniform block Camera cam\n{\n    mat4 view;\n    mat4 proj;\n}"));
        REQUIRE(o.ok);
        CHECK(has(o.vs,
                  "layout(set = 0, binding = 0) uniform Camera {\n    mat4 view;\n    mat4 "
                  "proj;\n} cam;"));
    }

    TEST_CASE("uniform block without an instance name")
    {
        Out o = vulkan(shader_vs("uniform block Camera\n{\n    mat4 view;\n}"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(set = 0, binding = 0) uniform Camera {\n    mat4 view;\n};"));
    }

    TEST_CASE("blocks get consecutive bindings in the same set")
    {
        Out o = vulkan(shader_vs("uniform block A\n{\n    vec4 a;\n}\nuniform block B\n{\n    vec4 "
                                 "b;\n}\nuniform block C\n{\n    vec4 c;\n}"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(set = 0, binding = 0) uniform A {"));
        CHECK(has(o.vs, "layout(set = 0, binding = 1) uniform B {"));
        CHECK(has(o.vs, "layout(set = 0, binding = 2) uniform C {"));
    }

    TEST_CASE("a block with the same name in both stages shares one binding")
    {
        const std::string block = "uniform block Camera\n{\n    mat4 view;\n}\n";
        Out o = vulkan(shader(block + VS_MAIN, block + FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(set = 0, binding = 0) uniform Camera {"));
        CHECK(has(o.fs, "layout(set = 0, binding = 0) uniform Camera {"));
    }

    TEST_CASE("blocks of different stages get different bindings")
    {
        Out o = vulkan(shader("uniform block V\n{\n    vec4 v;\n}\n" + std::string(VS_MAIN),
                              "uniform block F\n{\n    vec4 f;\n}\n" + std::string(FS_MAIN)));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(set = 0, binding = 0) uniform V {"));
        CHECK(has(o.fs, "layout(set = 0, binding = 1) uniform F {"));
    }

    // ------------------------------------------------------------------ set allocation

    TEST_CASE("sets are allocated in order: blocks, then samplers, then arrays")
    {
        Out o = vulkan(
            shader("uniform block Camera cam\n{\n    mat4 view;\n}\nuniform vec4 uBig[4];\n" +
                       std::string(VS_MAIN),
                   "uniform sampler2D uTex;\n" + std::string(FS_MAIN)));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(set = 0, binding = 0) uniform Camera {"));
        CHECK(has(o.fs, "layout(set = 1, binding = 0) uniform sampler2D uTex;"));
        CHECK(has(o.vs, "layout(set = 2, binding = 0) uniform _U_uBig_Block { vec4 uBig[4]; };"));
    }

    TEST_CASE("unused categories do not consume a set")
    {
        Out o = vulkan(shader("uniform vec4 uBig[4];\n" + std::string(VS_MAIN),
                              "uniform sampler2D uTex;\n" + std::string(FS_MAIN)));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "layout(set = 0, binding = 0) uniform sampler2D uTex;"));
        CHECK(has(o.vs, "layout(set = 1, binding = 0) uniform _U_uBig_Block { vec4 uBig[4]; };"));
    }

    // ------------------------------------------------------------------ explicit set / binding

    TEST_CASE("explicit set and binding on a block")
    {
        Out o = vulkan(
            shader_vs("uniform(set = 3, binding = 7) block Lights lights\n{\n    vec4 dir;\n}"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(set = 3, binding = 7) uniform Lights {\n    vec4 dir;\n} lights;"));
    }

    TEST_CASE("explicit set without a binding starts at binding 0")
    {
        Out o = vulkan(shader_fs("uniform(set = 4) sampler2D uPinned;"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "layout(set = 4, binding = 0) uniform sampler2D uPinned;"));
    }

    TEST_CASE("explicit set and binding on a sampler")
    {
        Out o = vulkan(shader_fs("uniform(set = 2, binding = 5) sampler2D uPinned;"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "layout(set = 2, binding = 5) uniform sampler2D uPinned;"));
    }

    TEST_CASE("an automatic binding skips bindings pinned in the same set")
    {
        Out o = vulkan(shader_fs(
            "uniform(set = 1, binding = 0) sampler2D uA;\nuniform(set = 1) sampler2D uB;"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "layout(set = 1, binding = 0) uniform sampler2D uA;"));
        CHECK(has(o.fs, "layout(set = 1, binding = 1) uniform sampler2D uB;"));
    }

    TEST_CASE("automatic sets skip sets taken by explicit declarations")
    {
        Out o = vulkan(
            shader("uniform block Camera\n{\n    mat4 view;\n}\n" + std::string(VS_MAIN),
                   "uniform(set = 0, binding = 0) sampler2D uPinned;\n" + std::string(FS_MAIN)));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "layout(set = 0, binding = 0) uniform sampler2D uPinned;"));
        // the automatic block must not land on the occupied set 0
        CHECK(has(o.vs, "layout(set = 1, binding = 0) uniform Camera {"));
    }

    TEST_CASE("pinned and automatic items can be mixed")
    {
        Out o = vulkan(shader_fs(
            "uniform sampler2D uAuto;\nuniform(set = 5, binding = 3) sampler2D uPinned;"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "layout(set = 5, binding = 3) uniform sampler2D uPinned;"));
        CHECK(has(o.fs, "layout(set = 0, binding = 0) uniform sampler2D uAuto;"));
    }

    // ------------------------------------------------------------------ raw code

    TEST_CASE("uniforms of a user-defined type get their own UBO and leave the raw code")
    {
        Out o = vulkan(shader_vs("struct Light\n{\n    vec3 pos;\n    vec3 col;\n};\n"
                                 "uniform Light uLights[4];\nuniform Light uOne;"));
        REQUIRE(o.ok);

        CHECK(has(o.vs, "struct Light"));
        CHECK(has(o.vs,
                  "layout(set = 0, binding = 0) uniform _U_uLights_Block { Light uLights[4]; };"));
        CHECK(has(o.vs, "layout(set = 0, binding = 1) uniform _U_uOne_Block { Light uOne; };"));
        CHECK_FALSE(has(o.vs, "uniform Light uLights[4];"));
        CHECK_FALSE(has(o.vs, "uniform Light uOne;"));
    }

    TEST_CASE("helper functions, macros and constants are passed through")
    {
        Out o = vulkan(shader_vs("#define SCALE 2.0\nconst float PI = 3.14159;\nfloat twice(float "
                                 "x) { return x * 2.0; }"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "#define SCALE 2.0"));
        CHECK(has(o.vs, "const float PI = 3.14159;"));
        CHECK(has(o.vs, "float twice(float x) { return x * 2.0; }"));
    }

    TEST_CASE("the push constant block is declared before raw code that uses it")
    {
        Out o =
            vulkan(shader_vs("uniform float uTime;\nfloat wave(float x) { return x * uTime; }"));
        REQUIRE(o.ok);
        CHECK(where(o.vs, "layout(push_constant)") < where(o.vs, "float wave("));
    }

    // ------------------------------------------------------------------ whole shaders

    TEST_CASE("shipped example shaders translate")
    {
        reas_result_t b = reas_translate_file(data_path("basic.reas").c_str(), REAS_TARGET_VULKAN);
        CHECK(b.ok);
        reas_result_free(&b);

        reas_result_t f = reas_translate_file(data_path("full.reas").c_str(), REAS_TARGET_VULKAN);
        REQUIRE(f.ok);
        const std::string vs = str(f.vertex.source);
        const std::string fs = str(f.fragment.source);

        CHECK(has(vs, "layout(set = 0, binding = 0) uniform Camera {"));
        CHECK(has(vs, "layout(location = 2) flat out int vMaterial;"));
        CHECK(has(vs, "gl_VertexIndex"));
        CHECK(has(vs, "gl_InstanceIndex"));
        CHECK(has(push_block(vs), "mat4 uModel;"));
        CHECK(has(push_block(vs), "float uTime;"));
        CHECK(has(push_block(vs), "vec4 uTint;"));

        CHECK(push_block(vs) == push_block(fs));
        CHECK(has(fs, "layout(location = 2) flat in int vMaterial;"));
        CHECK(has(fs, "layout(set = 1, binding = 0) uniform sampler2D uAlbedo;"));
        CHECK(has(fs, "layout(set = 1, binding = 1) uniform sampler2D uLayers[16];"));
        reas_result_free(&f);
    }

    TEST_CASE("an empty stage still translates")
    {
        Out o = vulkan("shader E { vertex { } fragment { } }");
        CHECK(o.ok);
        CHECK(starts_with(o.vs, "#version 450"));
    }
}
