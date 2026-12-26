// OpenGL 3.3 backend: GLSL 330 core.
#include "test_common.hpp"

using namespace reas_test;

TEST_SUITE("opengl33")
{
    TEST_CASE("both stages start with the version directive")
    {
        Out o = gl33(shader(VS_MAIN, FS_MAIN));
        REQUIRE(o.ok);
        CHECK(starts_with(o.vs, "#version 330 core\n"));
        CHECK(starts_with(o.fs, "#version 330 core\n"));
    }

    TEST_CASE("vertex inputs get sequential locations")
    {
        Out o = gl33(shader_vs("in vec3 aPos;\nin vec3 aNormal;\nin vec2 aUV;"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(location = 0) in vec3 aPos;"));
        CHECK(has(o.vs, "layout(location = 1) in vec3 aNormal;"));
        CHECK(has(o.vs, "layout(location = 2) in vec2 aUV;"));
    }

    TEST_CASE("vertex input locations count only inputs")
    {
        Out o = gl33(shader_vs("in vec3 aPos;\nout vec2 vUV;\nuniform mat4 uM;\nin vec2 aUV;"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(location = 0) in vec3 aPos;"));
        CHECK(has(o.vs, "layout(location = 1) in vec2 aUV;"));
    }

    TEST_CASE("vertex input arrays keep their size")
    {
        Out o = gl33(shader_vs("in vec3 aJoint[2];"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(location = 0) in vec3 aJoint[2];"));
    }

    TEST_CASE("varyings: vertex out and fragment in, flat is kept")
    {
        Out o = gl33(shader("out vec2 vUV;\nflat out int vId;\n" + std::string(VS_MAIN),
                            "in vec2 vUV;\nflat in int vId;\n" + std::string(FS_MAIN)));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "out vec2 vUV;"));
        CHECK(has(o.vs, "flat out int vId;"));
        CHECK(has(o.fs, "in vec2 vUV;"));
        CHECK(has(o.fs, "flat in int vId;"));

        // GLSL 330 has no explicit locations on varyings here
        CHECK_FALSE(has(o.vs, "layout(location = 0) out"));
        CHECK_FALSE(has(o.fs, "layout(location = 0) in"));
    }

    TEST_CASE("plain uniforms stay plain uniforms")
    {
        Out o = gl33(shader_vs("uniform mat4 uMVP;\nuniform float uTime;\nuniform vec4 uBig[4];"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "uniform mat4 uMVP;"));
        CHECK(has(o.vs, "uniform float uTime;"));
        CHECK(has(o.vs, "uniform vec4 uBig[4];"));
        CHECK_FALSE(has(o.vs, "push_constant"));
        CHECK_FALSE(has(o.vs, "set ="));
    }

    TEST_CASE("sampler uniforms")
    {
        Out o = gl33(shader_fs(
            "uniform sampler2D uTex;\nuniform samplerCube uSky;\nuniform sampler3D uVol;"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "uniform sampler2D uTex;"));
        CHECK(has(o.fs, "uniform samplerCube uSky;"));
        CHECK(has(o.fs, "uniform sampler3D uVol;"));
    }

    TEST_CASE("uniform block becomes a std140 block, with an instance name")
    {
        Out o = gl33(shader_vs("uniform block Camera cam\n{\n    mat4 view;\n    mat4 proj;\n}"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(std140) uniform Camera {\n    mat4 view;\n    mat4 proj;\n} cam;"));
    }

    TEST_CASE("uniform block without an instance name")
    {
        Out o = gl33(shader_vs("uniform block Camera\n{\n    mat4 view;\n}"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(std140) uniform Camera {\n    mat4 view;\n};"));
    }

    TEST_CASE("uniform block in the fragment stage")
    {
        Out o =
            gl33(shader_fs("uniform block Material mat\n{\n    vec4 tint;\n    float rough;\n}"));
        REQUIRE(o.ok);
        CHECK(has(o.fs,
                  "layout(std140) uniform Material {\n    vec4 tint;\n    float rough;\n} mat;"));
    }

    TEST_CASE("several uniform blocks keep their order")
    {
        Out o = gl33(
            shader_vs("uniform block A\n{\n    vec4 a;\n}\nuniform block B\n{\n    vec4 b;\n}"));
        REQUIRE(o.ok);
        REQUIRE(has(o.vs, "uniform A {"));
        REQUIRE(has(o.vs, "uniform B {"));
        CHECK(where(o.vs, "uniform A {") < where(o.vs, "uniform B {"));
    }

    TEST_CASE("explicit set and binding are dropped: GLSL 330 has no sets")
    {
        Out o = gl33(
            shader_vs("uniform(set = 3, binding = 7) block Lights lights\n{\n    vec4 dir;\n}\n"
                      "uniform(set = 4) sampler2D uPinned;"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(std140) uniform Lights {"));
        CHECK(has(o.vs, "uniform sampler2D uPinned;"));
        CHECK_FALSE(has(o.vs, "set ="));
        CHECK_FALSE(has(o.vs, "binding"));
        CHECK_FALSE(has(o.vs, "uniform("));
    }

    TEST_CASE("position is the vertex output alias")
    {
        Out o = gl33(shader("in vec3 aPos;\nvoid main() { position = vec4(aPos, 1.0); }", FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "gl_Position = vec4(aPos, 1.0);"));
        CHECK_FALSE(has(o.vs, " position ="));
    }

    TEST_CASE("position alias only rewrites plain assignments")
    {
        Out o =
            gl33(shader("void main() { position = vec4(1.0); float position2 = 1.0; }", FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "gl_Position = vec4(1.0);"));
        CHECK(has(o.vs, "float position2 = 1.0;"));
    }

    TEST_CASE("SE_VERTEX_ID and SE_INSTANCE_ID map to gl_VertexID and gl_InstanceID")
    {
        Out o = gl33(shader(
            "out float vV;\nout float vI;\n"
            "void main()\n{\n    vV = float(SE_VERTEX_ID);\n    vI = float(SE_INSTANCE_ID);\n"
            "    position = vec4(0.0);\n}",
            FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "float(gl_VertexID)"));
        CHECK(has(o.vs, "float(gl_InstanceID)"));
        CHECK_FALSE(has(o.vs, "SE_VERTEX_ID"));
        CHECK_FALSE(has(o.vs, "SE_INSTANCE_ID"));
        CHECK_FALSE(has(o.vs, "gl_VertexIndex"));
    }

    TEST_CASE("SE_* names are replaced as whole words only")
    {
        Out o = gl33(
            shader("void main() { int SE_VERTEX_ID_EXTRA = 1; position = vec4(0.0); }", FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "SE_VERTEX_ID_EXTRA"));
    }

    TEST_CASE("fragment output: an explicit out is declared as written")
    {
        Out o =
            gl33(shader(VS_MAIN, "out vec4 fragColor;\nvoid main() { fragColor = vec4(1.0); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "out vec4 fragColor;"));
        CHECK(has(o.fs, "fragColor = vec4(1.0);"));
        CHECK_FALSE(has(o.fs, "layout(location"));
        CHECK_FALSE(has(o.fs, "outColor"));
    }

    TEST_CASE("color is the fragment output alias of the first explicit out")
    {
        Out o = gl33(shader(VS_MAIN, "out vec4 fragColor;\nvoid main() { color = vec4(1.0); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "fragColor = vec4(1.0);"));
        CHECK_FALSE(has(o.fs, " color ="));
    }

    TEST_CASE("an out that is itself named color works as-is")
    {
        Out o = gl33(shader(VS_MAIN, "out vec4 color;\nvoid main() { color = vec4(1.0); }"));
        REQUIRE(o.ok);
        CHECK(count(o.fs, "out vec4 color;") == 1);
        CHECK(has(o.fs, "color = vec4(1.0);"));
    }

    TEST_CASE("with several outs the alias targets the first")
    {
        Out o = gl33(shader(VS_MAIN,
                            "out vec4 first;\nout vec4 second;\nvoid main() { color = vec4(1.0); "
                            "second = vec4(0.0); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "out vec4 first;"));
        CHECK(has(o.fs, "out vec4 second;"));
        CHECK(has(o.fs, "first = vec4(1.0);"));
        CHECK(has(o.fs, "second = vec4(0.0);"));
    }

    TEST_CASE("writing outColor directly declares it")
    {
        Out o = gl33(shader(VS_MAIN, "void main() { outColor = vec4(1.0); }"));
        REQUIRE(o.ok);
        CHECK(count(o.fs, "out vec4 outColor;") == 1);
    }

    TEST_CASE("sampler array access with a dynamic index goes through a helper")
    {
        Out o = gl33(shader_fs(
            "in vec2 vUV;\nflat in int vIdx;\nout vec4 color;\nuniform sampler2D uTexArr[16];\n"
            "void main() { color = texture(uTexArr[vIdx], vUV); }"));
        REQUIRE(o.ok);

        CHECK(has(o.fs, "vec4 sample_uTexArr(int slot, vec2 uv) {"));
        CHECK(has(o.fs, "switch (slot) {"));
        CHECK(has(o.fs, "case 0: return texture(uTexArr[0], uv);"));
        CHECK(has(o.fs, "case 15: return texture(uTexArr[15], uv);"));
        CHECK(has(o.fs, "color = sample_uTexArr(vIdx, vUV);"));

        // the helper must be declared before it is used
        CHECK(where(o.fs, "vec4 sample_uTexArr(") < where(o.fs, "sample_uTexArr(vIdx"));
    }

    TEST_CASE("plain texture() calls are untouched")
    {
        Out o = gl33(shader_fs("in vec2 vUV;\nout vec4 color;\nuniform sampler2D uTex;\n"
                               "void main() { color = texture(uTex, vUV); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "color = texture(uTex, vUV);"));
        CHECK_FALSE(has(o.fs, "sample_"));
    }

    TEST_CASE("sampler array: nested parentheses in the coordinate argument")
    {
        Out o =
            gl33(shader_fs("in vec2 vUV;\nout vec4 color;\nuniform sampler2D uT[16];\n"
                           "void main() { color = texture(uT[2], vec2(vUV.x, 1.0 - vUV.y)); }"));
        REQUIRE(o.ok);
        CHECK(has(o.fs, "color = sample_uT(2, vec2(vUV.x, 1.0 - vUV.y));"));
    }

    TEST_CASE("sampler array: one helper per array, even when used many times")
    {
        Out o = gl33(shader_fs(
            "in vec2 vUV;\nout vec4 color;\nuniform sampler2D uA[16];\nuniform sampler2D uB[16];\n"
            "void main()\n{\n    color = texture(uA[0], vUV) + texture(uA[1], vUV) + "
            "texture(uB[3], vUV);\n}"));
        REQUIRE(o.ok);
        CHECK(count(o.fs, "vec4 sample_uA(int slot, vec2 uv) {") == 1);
        CHECK(count(o.fs, "vec4 sample_uB(int slot, vec2 uv) {") == 1);
        CHECK(has(o.fs, "sample_uA(0, vUV) + sample_uA(1, vUV) + sample_uB(3, vUV)"));
    }

    TEST_CASE("sampler array helpers are generated for the fragment stage only")
    {
        Out o = gl33(shader_fs("uniform sampler2D uT[16];\nout vec4 color;\nvoid main() { color = "
                               "texture(uT[1], vec2(0.0)); }"));
        REQUIRE(o.ok);
        CHECK_FALSE(has(o.vs, "sample_"));
    }

    TEST_CASE("helper functions, structs, constants and macros are passed through in order")
    {
        Out o = gl33(shader_vs("#define SCALE 2.0\n"
                               "const float PI = 3.14159;\n"
                               "struct Light\n{\n    vec3 pos;\n};\n"
                               "float twice(float x) { return x * 2.0; }"));
        REQUIRE(o.ok);

        const std::size_t def = where(o.vs, "#define SCALE 2.0");
        const std::size_t cst = where(o.vs, "const float PI = 3.14159;");
        const std::size_t str_ = where(o.vs, "struct Light");
        const std::size_t fn = where(o.vs, "float twice(float x)");
        const std::size_t mn = where(o.vs, "void main()");

        REQUIRE(def != std::string::npos);
        REQUIRE(cst != std::string::npos);
        REQUIRE(str_ != std::string::npos);
        REQUIRE(fn != std::string::npos);
        REQUIRE(mn != std::string::npos);
        CHECK(def < cst);
        CHECK(cst < str_);
        CHECK(str_ < fn);
        CHECK(fn < mn);
    }

    TEST_CASE("uniforms of a user-defined type are passed through")
    {
        Out o = gl33(shader_vs("struct Light\n{\n    vec3 pos;\n};\nuniform Light uLights[4];"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "uniform Light uLights[4];"));
    }

    TEST_CASE("comments between declarations do not reach the output")
    {
        Out o =
            gl33(shader_vs("// a note about aPos\nin vec3 aPos;\n/* block note */\nin vec2 aUV;"));
        REQUIRE(o.ok);
        CHECK_FALSE(has(o.vs, "a note about aPos"));
        CHECK_FALSE(has(o.vs, "block note"));
    }

    TEST_CASE("comments after a declaration are dropped and the declaration stays intact")
    {
        Out o = gl33(shader_vs(
            "in vec3 aPos; // position\nuniform mat4 uM; /* matrix */\nout vec2 vUV; // varying"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "layout(location = 0) in vec3 aPos;\n"));
        CHECK(has(o.vs, "uniform mat4 uM;\n"));
        CHECK(has(o.vs, "out vec2 vUV;\n"));
        CHECK_FALSE(has(o.vs, ";;"));
        CHECK_FALSE(has(o.vs, "// position"));
    }

    TEST_CASE("comments inside helper functions are preserved")
    {
        Out o = gl33(shader_vs("float helper(float x)\n{\n    // keep me\n    return x;\n}"));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "// keep me"));
    }

    TEST_CASE("comments inside main() are preserved")
    {
        Out o = gl33(shader(
            "void main()\n{\n    // keep me\n    position = vec4(0.0); // and me\n}", FS_MAIN));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "// keep me"));
        CHECK(has(o.vs, "// and me"));
    }

    TEST_CASE("output sections come in a fixed order: inputs, blocks, uniforms, outputs")
    {
        Out o = gl33(shader(
            "in vec3 aPos;\nout vec2 vUV;\nuniform mat4 uM;\nuniform block B\n{\n    vec4 b;\n}\n" +
                std::string(VS_MAIN),
            FS_MAIN));
        REQUIRE(o.ok);
        const std::size_t in_ = where(o.vs, "in vec3 aPos;");
        const std::size_t blk = where(o.vs, "uniform B {");
        const std::size_t uni = where(o.vs, "uniform mat4 uM;");
        const std::size_t out = where(o.vs, "out vec2 vUV;");
        const std::size_t main_ = where(o.vs, "void main()");

        CHECK(in_ < blk);
        CHECK(blk < uni);
        CHECK(uni < out);
        CHECK(out < main_);
    }

    TEST_CASE("an empty vertex stage still translates")
    {
        Out o = gl33("shader E { vertex { } fragment { } }");
        CHECK(o.ok);
        CHECK(starts_with(o.vs, "#version 330 core"));
    }

    TEST_CASE("shipped example shaders translate")
    {
        reas_result_t b =
            reas_translate_file(data_path("basic.reas").c_str(), REAS_TARGET_OPENGL33);
        CHECK(b.ok);
        reas_result_free(&b);

        reas_result_t f = reas_translate_file(data_path("full.reas").c_str(), REAS_TARGET_OPENGL33);
        REQUIRE(f.ok);
        const std::string vs = str(f.vertex.source);
        const std::string fs = str(f.fragment.source);

        CHECK(has(vs, "layout(std140) uniform Camera {"));
        CHECK(has(vs, "} cam;"));
        CHECK(has(vs, "flat out int vMaterial;"));
        CHECK(has(vs, "gl_VertexID"));
        CHECK(has(vs, "float wave(float x)"));
        CHECK(has(fs, "uniform sampler2D uLayers[16];"));
        CHECK(has(fs, "sample_uLayers(vMaterial, vUV)"));
        reas_result_free(&f);
    }
}
