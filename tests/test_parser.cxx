// The .reas parser: reas_parse() and reas_parse_variable_decl().
#include "test_common.hpp"

using namespace reas_test;

namespace
{

std::string S(const char *s)
{
    return str(s);
}

const reas_var_t *find_var(const reas_stage_ast_t &st, const char *name)
{
    for (std::size_t i = 0; i < st.var_count; ++i)
    {
        if (std::string(st.vars[i].name) == name)
            return &st.vars[i];
    }
    return nullptr;
}

} // namespace

TEST_SUITE("parser")
{
    // ------------------------------------------------------------------ top level

    TEST_CASE("the shader name and both stages are recognised")
    {
        Ast a(shader(VS_MAIN, FS_MAIN, "Foo"));

        CHECK(a.ast.parse_error == nullptr);
        CHECK(S(a.ast.name) == "Foo");
        CHECK(a.ast.vertex.present);
        CHECK(a.ast.fragment.present);
    }

    TEST_CASE("a missing stage is not present")
    {
        Ast v("shader S { vertex { void main() { } } }");
        CHECK(v.ast.vertex.present);
        CHECK_FALSE(v.ast.fragment.present);

        Ast f("shader S { fragment { void main() { } } }");
        CHECK_FALSE(f.ast.vertex.present);
        CHECK(f.ast.fragment.present);

        Ast none("shader S { }");
        CHECK_FALSE(none.ast.vertex.present);
        CHECK_FALSE(none.ast.fragment.present);
        CHECK(none.ast.parse_error == nullptr);
    }

    TEST_CASE("stage order does not matter")
    {
        Ast a("shader S { fragment { void main() { } } vertex { void main() { } } }");
        CHECK(a.ast.vertex.present);
        CHECK(a.ast.fragment.present);
    }

    TEST_CASE("the shader name may contain digits and underscores")
    {
        Ast a("shader My_Shader_2 { }");
        CHECK(S(a.ast.name) == "My_Shader_2");
    }

    TEST_CASE("NULL source is a parse error")
    {
        reas_shader_ast_t ast = reas_parse(nullptr);
        REQUIRE(ast.parse_error != nullptr);
        CHECK(S(ast.parse_error) == "Empty source");
        reas_shader_ast_free(&ast);
    }

    TEST_CASE("parse errors carry a message and no stages")
    {
        Ast a("nonsense");
        REQUIRE(a.ast.parse_error != nullptr);
        CHECK(S(a.ast.parse_error) == "Expected 'shader' at top level (line 1)");
        CHECK(a.ast.name == nullptr);
        CHECK_FALSE(a.ast.vertex.present);
    }

    TEST_CASE("the line number in an error counts newlines and comments")
    {
        Ast a("// one\n/* two\n three */\nbogus");
        REQUIRE(a.ast.parse_error != nullptr);
        CHECK(S(a.ast.parse_error) == "Expected 'shader' at top level (line 4)");
    }

    TEST_CASE("a name is required after 'shader'")
    {
        Ast a("shader {");
        REQUIRE(a.ast.parse_error != nullptr);
        CHECK(S(a.ast.parse_error) == "Expected shader name after 'shader'");
    }

    TEST_CASE("a stage needs an opening brace")
    {
        Ast a("shader S { fragment void main() { } }");
        REQUIRE(a.ast.parse_error != nullptr);
        CHECK(S(a.ast.parse_error) == "Expected '{' after 'fragment'");
    }

    TEST_CASE("unknown stage blocks are skipped and do not disturb known ones")
    {
        Ast a("shader S { compute { in vec3 x; void main() { } } vertex { in vec3 a; void main() { "
              "} } }");
        CHECK(a.ast.parse_error == nullptr);
        CHECK(a.ast.vertex.present);
        CHECK(a.ast.vertex.var_count == 1);
        CHECK_FALSE(a.ast.fragment.present);
    }

    TEST_CASE("a byte order mark is skipped")
    {
        Ast a("\xEF\xBB\xBF"
              "shader Bom { }");
        CHECK(a.ast.parse_error == nullptr);
        CHECK(S(a.ast.name) == "Bom");
    }

    TEST_CASE("line and block comments are skipped between tokens")
    {
        Ast a("// c1\nshader /* c2 */ Name // c3\n{ /* c4 */ vertex // c5\n{ void main() { } } }");
        CHECK(a.ast.parse_error == nullptr);
        CHECK(S(a.ast.name) == "Name");
        CHECK(a.ast.vertex.present);
    }

    TEST_CASE("nested braces in a stage body do not end the stage early")
    {
        const std::string src =
            shader_vs("in vec3 aPos;\n"
                      "void main()\n"
                      "{\n"
                      "    if (aPos.x > 0.0)\n"
                      "    {\n"
                      "        for (int i = 0; i < 3; ++i) { position = vec4(aPos, 1.0); }\n"
                      "    }\n"
                      "}");
        Ast a(src);
        CHECK(a.ast.parse_error == nullptr);
        CHECK(a.ast.fragment.present);
        CHECK(has(S(a.ast.vertex.body), "for (int i = 0; i < 3; ++i)"));
    }

    TEST_CASE("the stage body starts at main() and keeps everything after it")
    {
        Ast a(shader_vs("in vec3 aPos;"));
        const std::string body = S(a.ast.vertex.body);

        CHECK(starts_with(body, "void main()"));
        CHECK(has(body, "position = vec4(0.0);"));
    }

    TEST_CASE("a stage without main() has an empty body")
    {
        Ast a("shader S { vertex { in vec3 aPos; } }");
        CHECK(S(a.ast.vertex.body).empty());
        CHECK(a.ast.vertex.var_count == 1);
    }

    // ------------------------------------------------------------------ variables

    TEST_CASE("variables are collected in declaration order")
    {
        Ast a(shader_vs("in vec3 aPos;\n"
                        "in vec2 aUV;\n"
                        "out vec2 vUV;\n"
                        "uniform mat4 uMVP;\n"
                        "uniform sampler2D uTex;"));

        const reas_stage_ast_t &v = a.ast.vertex;
        REQUIRE(v.var_count == 5);

        CHECK(S(v.vars[0].qualifier) == "in");
        CHECK(S(v.vars[0].type) == "vec3");
        CHECK(S(v.vars[0].name) == "aPos");

        CHECK(S(v.vars[1].name) == "aUV");
        CHECK(S(v.vars[2].qualifier) == "out");
        CHECK(S(v.vars[2].name) == "vUV");

        CHECK(S(v.vars[3].qualifier) == "uniform");
        CHECK(S(v.vars[3].type) == "mat4");

        CHECK(S(v.vars[4].type) == "sampler2D");
        CHECK(S(v.vars[4].name) == "uTex");
    }

    TEST_CASE("the flat qualifier is recorded")
    {
        Ast a(shader_vs("flat out int vId;\nout float vPlain;"));
        const reas_var_t *flat = find_var(a.ast.vertex, "vId");
        const reas_var_t *plain = find_var(a.ast.vertex, "vPlain");
        REQUIRE(flat != nullptr);
        REQUIRE(plain != nullptr);

        CHECK(flat->is_flat);
        CHECK(S(flat->qualifier) == "out");
        CHECK(S(flat->type) == "int");
        CHECK_FALSE(plain->is_flat);
    }

    TEST_CASE("array sizes are recorded")
    {
        Ast a(shader_vs("uniform vec4 uBig[4];\n"
                        "uniform vec4 uSpaced [8];\n"
                        "uniform vec4 uConst[COUNT];\n"
                        "uniform vec4 uNone;"));

        const reas_var_t *big = find_var(a.ast.vertex, "uBig");
        const reas_var_t *spaced = find_var(a.ast.vertex, "uSpaced");
        const reas_var_t *konst = find_var(a.ast.vertex, "uConst");
        const reas_var_t *none = find_var(a.ast.vertex, "uNone");
        REQUIRE(big != nullptr);
        REQUIRE(spaced != nullptr);
        REQUIRE(konst != nullptr);
        REQUIRE(none != nullptr);

        CHECK(S(big->array_size) == "4");
        CHECK(S(spaced->array_size) == "8");
        CHECK(S(konst->array_size) == "COUNT");
        CHECK(none->array_size == nullptr);
    }

    TEST_CASE("every known GLSL type is accepted as a variable type")
    {
        const char *types[] = {"float", "int",    "uint",   "bool",   "vec2",  "vec3",
                               "vec4",  "ivec2",  "ivec3",  "ivec4",  "uvec2", "uvec3",
                               "uvec4", "bvec2",  "bvec3",  "bvec4",  "mat2",  "mat3",
                               "mat4",  "mat2x3", "mat4x4", "double", "dvec3"};

        for (const char *t : types)
        {
            CAPTURE(t);
            Ast a(shader_vs(std::string("uniform ") + t + " uX;"));
            REQUIRE(a.ast.vertex.var_count == 1);
            CHECK(S(a.ast.vertex.vars[0].type) == t);
        }
    }

    TEST_CASE("every sampler type is accepted")
    {
        const char *types[] = {"sampler2D",
                               "sampler2DArray",
                               "samplerCube",
                               "sampler2DShadow",
                               "samplerCubeArray",
                               "sampler3D",
                               "sampler2DMS"};

        for (const char *t : types)
        {
            CAPTURE(t);
            Ast a(shader_fs(std::string("uniform ") + t + " uS;"));
            REQUIRE(a.ast.fragment.var_count == 1);
            CHECK(S(a.ast.fragment.vars[0].type) == t);
        }
    }

    TEST_CASE("variables of an unknown type are kept as raw code, not as variables")
    {
        Ast a(shader_vs("uniform Light uLight;\nin vec3 aPos;"));

        CHECK(a.ast.vertex.var_count == 1);
        CHECK(S(a.ast.vertex.raw_code).find("uniform Light uLight;") != std::string::npos);
    }

    TEST_CASE("legacy attribute and varying are parsed as qualifiers")
    {
        Ast a(shader_vs("attribute vec3 aOld;\nvarying vec2 vOld;"));
        const reas_var_t *attr = find_var(a.ast.vertex, "aOld");
        const reas_var_t *vary = find_var(a.ast.vertex, "vOld");
        REQUIRE(attr != nullptr);
        REQUIRE(vary != nullptr);
        CHECK(S(attr->qualifier) == "attribute");
        CHECK(S(vary->qualifier) == "varying");
    }

    TEST_CASE("each stage keeps its own variables")
    {
        Ast a(shader("in vec3 aPos;\nout vec2 vUV;\n" + std::string(VS_MAIN),
                     "in vec2 vUV;\nuniform sampler2D uTex;\nout vec4 color;\n" +
                         std::string(FS_MAIN)));

        CHECK(a.ast.vertex.var_count == 2);
        CHECK(a.ast.fragment.var_count == 3);
        CHECK(find_var(a.ast.vertex, "uTex") == nullptr);
        CHECK(find_var(a.ast.fragment, "aPos") == nullptr);
    }

    TEST_CASE("full-line comments between declarations are ignored")
    {
        Ast a(shader_vs("// first\nin vec3 aPos;\n/* block */\nin vec2 aUV;\n// last"));
        CHECK(a.ast.vertex.var_count == 2);
        CHECK(S(a.ast.vertex.raw_code).empty());
    }

    TEST_CASE("blank lines and indentation do not matter")
    {
        Ast a(shader_vs("\n\n        in vec3 aPos;\n\n\t\tin vec2 aUV;\n\n"));
        CHECK(a.ast.vertex.var_count == 2);
    }

    // ------------------------------------------------------------------ comments

    TEST_CASE("a comment after a declaration is not part of it")
    {
        Ast a(shader_vs("in vec3 aPos; // position\n"
                        "in vec2 aUV; /* uv */\n"
                        "uniform mat4 uMVP; // matrix\n"
                        "flat out int vId; // id\n"
                        "uniform vec4 uBig[4]; // array\n"
                        "uniform sampler2D uTex; /* tex */"));

        const reas_stage_ast_t &v = a.ast.vertex;
        REQUIRE(v.var_count == 6);
        CHECK(S(v.vars[0].name) == "aPos");
        CHECK(S(v.vars[1].name) == "aUV");
        CHECK(S(v.vars[2].name) == "uMVP");
        CHECK(S(v.vars[3].name) == "vId");
        CHECK(v.vars[3].is_flat);
        CHECK(S(v.vars[4].name) == "uBig");
        CHECK(S(v.vars[4].array_size) == "4");
        CHECK(S(v.vars[5].name) == "uTex");
        CHECK(S(v.raw_code).empty());
    }

    TEST_CASE("a comment after uniform(set, binding) is not part of it")
    {
        Ast a(shader_fs("uniform(set = 2, binding = 5) sampler2D uPinned; // pinned"));
        REQUIRE(a.ast.fragment.var_count == 1);
        CHECK(S(a.ast.fragment.vars[0].name) == "uPinned");
        CHECK(a.ast.fragment.vars[0].explicit_set == 2);
        CHECK(a.ast.fragment.vars[0].explicit_binding == 5);
    }

    TEST_CASE("a block comment in front of a declaration")
    {
        Ast a(shader_vs("/* the position */ in vec3 aPos;"));
        REQUIRE(a.ast.vertex.var_count == 1);
        CHECK(S(a.ast.vertex.vars[0].name) == "aPos");
    }

    TEST_CASE("a multi-line block comment between declarations is skipped whole")
    {
        Ast a(shader_vs("in vec3 aPos;\n"
                        "/*\n"
                        " * this explains the next input\n"
                        " * and must not leak into the code\n"
                        " */\n"
                        "in vec2 aUV;"));
        CHECK(a.ast.vertex.var_count == 2);
        CHECK(S(a.ast.vertex.raw_code).empty());
    }

    TEST_CASE("comments inside raw code are kept")
    {
        Ast a(shader_vs("float helper(float x)\n"
                        "{\n"
                        "    // keep this note\n"
                        "    return x; /* and this one */\n"
                        "}"));
        CHECK(has(S(a.ast.vertex.raw_code), "// keep this note"));
        CHECK(has(S(a.ast.vertex.raw_code), "/* and this one */"));
    }

    TEST_CASE("comments in a uniform block: line, trailing, block and after the closing brace")
    {
        Ast a(shader_vs("uniform block Camera cam\n"
                        "{\n"
                        "    // the view matrix\n"
                        "    mat4 view; // trailing\n"
                        "    /* the projection */\n"
                        "    mat4 proj;\n"
                        "    vec4 eye; /* eye */\n"
                        "} // end of the block"));

        REQUIRE(a.ast.vertex.ubo_count == 1);
        const reas_ubo_block_t &u = a.ast.vertex.ubos[0];
        CHECK(S(u.block_name) == "Camera");
        CHECK(S(u.inst_name) == "cam");
        REQUIRE(u.field_count == 3);
        CHECK(S(u.fields[0].name) == "view");
        CHECK(S(u.fields[1].name) == "proj");
        CHECK(S(u.fields[2].name) == "eye");
    }

    TEST_CASE("comments in a uniform block whose brace is on the header line")
    {
        Ast a(shader_vs("uniform block Camera cam { // the camera\n"
                        "    // first\n"
                        "    mat4 view;\n"
                        "    mat4 proj; // second\n"
                        "}"));
        REQUIRE(a.ast.vertex.ubo_count == 1);
        CHECK(a.ast.vertex.ubos[0].field_count == 2);
    }

    TEST_CASE("a multi-line block comment inside a uniform block is not a field")
    {
        Ast a(shader_vs("uniform block Camera cam\n"
                        "{\n"
                        "    /*\n"
                        "     * mat4 hidden;\n"
                        "     * explains the matrices\n"
                        "     */\n"
                        "    mat4 view;\n"
                        "    mat4 proj;\n"
                        "}"));
        REQUIRE(a.ast.vertex.ubo_count == 1);
        const reas_ubo_block_t &u = a.ast.vertex.ubos[0];
        REQUIRE(u.field_count == 2);
        CHECK(S(u.fields[0].name) == "view");
        CHECK(S(u.fields[1].name) == "proj");
    }

    TEST_CASE("a comment after the uniform block header")
    {
        Ast a(shader_vs("uniform block Camera cam // header note\n{\n    mat4 view;\n}"));
        REQUIRE(a.ast.vertex.ubo_count == 1);
        CHECK(S(a.ast.vertex.ubos[0].inst_name) == "cam");
        CHECK(a.ast.vertex.ubos[0].field_count == 1);
    }

    TEST_CASE("a comment inside a one-line block")
    {
        Ast a(shader_vs("uniform block Small { vec4 a; /* x */ float b; }"));
        REQUIRE(a.ast.vertex.ubo_count == 1);
        CHECK(a.ast.vertex.ubos[0].field_count == 2);
    }

    TEST_CASE("integer samplers are samplers")
    {
        Ast a(shader_fs("uniform usampler2D uIds;\nuniform isampler2D uSigned;"));
        REQUIRE(a.ast.fragment.var_count == 2);
        CHECK(S(a.ast.fragment.vars[0].type) == "usampler2D");
        CHECK(S(a.ast.fragment.vars[1].type) == "isampler2D");
        CHECK(reas_is_sampler_type(a.ast.fragment.vars[0].type));
        CHECK(reas_is_sampler_type(a.ast.fragment.vars[1].type));
    }

    // ------------------------------------------------------------------ raw code

    TEST_CASE("helper functions, structs, constants and macros are raw code")
    {
        Ast a(shader_vs("#define SCALE 2.0\n"
                        "const float PI = 3.14159;\n"
                        "struct Light\n"
                        "{\n"
                        "    vec3 pos;\n"
                        "    vec3 col;\n"
                        "};\n"
                        "float twice(float x) { return x * 2.0; }\n"
                        "in vec3 aPos;"));

        const std::string raw = S(a.ast.vertex.raw_code);
        CHECK(a.ast.vertex.var_count == 1);
        CHECK(has(raw, "#define SCALE 2.0"));
        CHECK(has(raw, "const float PI = 3.14159;"));
        CHECK(has(raw, "struct Light"));
        CHECK(has(raw, "vec3 pos;"));
        CHECK(has(raw, "float twice(float x) { return x * 2.0; }"));
        CHECK_FALSE(has(raw, "in vec3 aPos"));
    }

    TEST_CASE("a multi-line helper function is kept whole")
    {
        Ast a(shader_fs("float helper(float x)\n"
                        "{\n"
                        "    if (x > 0.5)\n"
                        "    {\n"
                        "        return 1.0;\n"
                        "    }\n"
                        "    return 0.0;\n"
                        "}"));

        const std::string raw = S(a.ast.fragment.raw_code);
        CHECK(has(raw, "float helper(float x)"));
        CHECK(has(raw, "return 1.0;"));
        CHECK(has(raw, "return 0.0;"));
        CHECK(count(raw, "{") == count(raw, "}"));
    }

    TEST_CASE("a stage with no raw code has an empty raw_code")
    {
        Ast a(shader_vs("in vec3 aPos;"));
        CHECK(S(a.ast.vertex.raw_code).empty());
    }

    // ------------------------------------------------------------------ uniform blocks

    TEST_CASE("uniform block: name, no instance, fields")
    {
        Ast a(shader_vs("uniform block Camera\n"
                        "{\n"
                        "    mat4 view;\n"
                        "    mat4 proj;\n"
                        "    vec4 eye;\n"
                        "}"));

        REQUIRE(a.ast.vertex.ubo_count == 1);
        const reas_ubo_block_t &u = a.ast.vertex.ubos[0];

        CHECK(S(u.block_name) == "Camera");
        CHECK(u.inst_name == nullptr);
        CHECK(S(u.layout_qual) == "std140");
        CHECK(u.explicit_set == -1);
        CHECK(u.explicit_binding == -1);

        REQUIRE(u.field_count == 3);
        CHECK(S(u.fields[0].type) == "mat4");
        CHECK(S(u.fields[0].name) == "view");
        CHECK(S(u.fields[1].type) == "mat4");
        CHECK(S(u.fields[1].name) == "proj");
        CHECK(S(u.fields[2].type) == "vec4");
        CHECK(S(u.fields[2].name) == "eye");

        CHECK(a.ast.vertex.var_count == 0);
    }

    TEST_CASE("uniform block: instance name")
    {
        Ast a(shader_vs("uniform block Camera cam\n{\n    mat4 view;\n}"));
        REQUIRE(a.ast.vertex.ubo_count == 1);
        CHECK(S(a.ast.vertex.ubos[0].block_name) == "Camera");
        CHECK(S(a.ast.vertex.ubos[0].inst_name) == "cam");
    }

    TEST_CASE("uniform block: the opening brace may be on the header line")
    {
        Ast a(shader_vs("uniform block Camera cam {\n    mat4 view;\n    mat4 proj;\n}"));
        REQUIRE(a.ast.vertex.ubo_count == 1);
        CHECK(S(a.ast.vertex.ubos[0].inst_name) == "cam");
        CHECK(a.ast.vertex.ubos[0].field_count == 2);
    }

    TEST_CASE("uniform block: a one-line block")
    {
        Ast a(shader_vs("uniform block Small { vec4 a; float b; }"));
        REQUIRE(a.ast.vertex.ubo_count == 1);
        const reas_ubo_block_t &u = a.ast.vertex.ubos[0];
        CHECK(S(u.block_name) == "Small");
        REQUIRE(u.field_count == 2);
        CHECK(S(u.fields[0].name) == "a");
        CHECK(S(u.fields[1].name) == "b");
    }

    TEST_CASE("uniform block: 'Block' with a capital letter works too")
    {
        Ast a(shader_vs("uniform Block Lights\n{\n    vec4 dir;\n}"));
        REQUIRE(a.ast.vertex.ubo_count == 1);
        CHECK(S(a.ast.vertex.ubos[0].block_name) == "Lights");
    }

    TEST_CASE("uniform block: a closing '};' is accepted")
    {
        Ast a(shader_vs("uniform block Camera\n{\n    mat4 view;\n};"));
        REQUIRE(a.ast.vertex.ubo_count == 1);
        CHECK(a.ast.vertex.ubos[0].field_count == 1);
    }

    TEST_CASE("uniform block: several blocks in one stage keep their order")
    {
        Ast a(shader_vs("uniform block A\n{\n    vec4 a;\n}\n"
                        "uniform block B\n{\n    vec4 b;\n}\n"
                        "uniform block C\n{\n    vec4 c;\n}"));
        REQUIRE(a.ast.vertex.ubo_count == 3);
        CHECK(S(a.ast.vertex.ubos[0].block_name) == "A");
        CHECK(S(a.ast.vertex.ubos[1].block_name) == "B");
        CHECK(S(a.ast.vertex.ubos[2].block_name) == "C");
    }

    TEST_CASE("uniform block: variables around a block are still found")
    {
        Ast a(shader_vs("in vec3 aPos;\n"
                        "uniform block B\n{\n    vec4 b;\n}\n"
                        "uniform mat4 uMVP;"));
        CHECK(a.ast.vertex.var_count == 2);
        CHECK(a.ast.vertex.ubo_count == 1);
    }

    TEST_CASE("uniform block: array-typed and scalar fields")
    {
        Ast a(shader_vs(
            "uniform block Mixed\n{\n    float f;\n    int i;\n    vec3 v;\n    mat3 m;\n}"));
        REQUIRE(a.ast.vertex.ubo_count == 1);
        const reas_ubo_block_t &u = a.ast.vertex.ubos[0];
        REQUIRE(u.field_count == 4);
        CHECK(S(u.fields[0].type) == "float");
        CHECK(S(u.fields[1].type) == "int");
        CHECK(S(u.fields[2].type) == "vec3");
        CHECK(S(u.fields[3].type) == "mat3");
    }

    TEST_CASE("blocks of both stages are kept apart")
    {
        Ast a(shader("uniform block V\n{\n    vec4 v;\n}\n" + std::string(VS_MAIN),
                     "uniform block F\n{\n    vec4 f;\n}\n" + std::string(FS_MAIN)));
        REQUIRE(a.ast.vertex.ubo_count == 1);
        REQUIRE(a.ast.fragment.ubo_count == 1);
        CHECK(S(a.ast.vertex.ubos[0].block_name) == "V");
        CHECK(S(a.ast.fragment.ubos[0].block_name) == "F");
    }

    // ------------------------------------------------------------------ explicit set / binding

    TEST_CASE("uniform(set, binding): on a block")
    {
        Ast a(shader_vs("uniform(set = 3, binding = 7) block Lights lights\n{\n    vec4 dir;\n}"));
        REQUIRE(a.ast.vertex.ubo_count == 1);
        const reas_ubo_block_t &u = a.ast.vertex.ubos[0];

        CHECK(S(u.block_name) == "Lights");
        CHECK(S(u.inst_name) == "lights");
        CHECK(u.explicit_set == 3);
        CHECK(u.explicit_binding == 7);
    }

    TEST_CASE("uniform(set, binding): set alone leaves the binding open")
    {
        Ast a(shader_vs("uniform(set = 4) block Lights\n{\n    vec4 dir;\n}"));
        REQUIRE(a.ast.vertex.ubo_count == 1);
        CHECK(a.ast.vertex.ubos[0].explicit_set == 4);
        CHECK(a.ast.vertex.ubos[0].explicit_binding == -1);
    }

    TEST_CASE("uniform(set, binding): on a variable")
    {
        Ast a(shader_fs("uniform(set = 2, binding = 5) sampler2D uPinned;"));
        REQUIRE(a.ast.fragment.var_count == 1);
        const reas_var_t &v = a.ast.fragment.vars[0];

        CHECK(S(v.qualifier) == "uniform");
        CHECK(S(v.type) == "sampler2D");
        CHECK(S(v.name) == "uPinned");
        CHECK(v.explicit_set == 2);
        CHECK(v.explicit_binding == 5);
    }

    TEST_CASE("uniform(set, binding): whitespace and ordering are flexible")
    {
        Ast a(shader_fs("uniform( set=1 , binding = 3 ) sampler2D uA;\n"
                        "uniform(binding = 6, set = 2) sampler2D uB;\n"
                        "uniform(set=9) sampler2D uC;"));

        const reas_var_t *a_ = find_var(a.ast.fragment, "uA");
        const reas_var_t *b_ = find_var(a.ast.fragment, "uB");
        const reas_var_t *c_ = find_var(a.ast.fragment, "uC");
        REQUIRE(a_ != nullptr);
        REQUIRE(b_ != nullptr);
        REQUIRE(c_ != nullptr);

        CHECK(a_->explicit_set == 1);
        CHECK(a_->explicit_binding == 3);
        CHECK(b_->explicit_set == 2);
        CHECK(b_->explicit_binding == 6);
        CHECK(c_->explicit_set == 9);
        CHECK(c_->explicit_binding == -1);
    }

    TEST_CASE("variables without uniform(...) have no explicit set or binding")
    {
        Ast a(shader_fs("uniform sampler2D uPlain;\nin vec2 vUV;"));
        for (std::size_t i = 0; i < a.ast.fragment.var_count; ++i)
        {
            CHECK(a.ast.fragment.vars[i].explicit_set == -1);
            CHECK(a.ast.fragment.vars[i].explicit_binding == -1);
        }
    }

    // ------------------------------------------------------------------ reas_parse_variable_decl

    TEST_CASE("reas_parse_variable_decl: qualifier, type and name")
    {
        Decl d("in vec3 x;");
        REQUIRE(d.ok);
        CHECK(S(d.var.qualifier) == "in");
        CHECK(S(d.var.type) == "vec3");
        CHECK(S(d.var.name) == "x");
        CHECK(d.var.array_size == nullptr);
        CHECK_FALSE(d.var.is_flat);
    }

    TEST_CASE("reas_parse_variable_decl: defaults for location, binding and explicit values")
    {
        Decl d("in vec3 x;");
        REQUIRE(d.ok);
        CHECK(d.var.location == -1);
        CHECK(d.var.binding == -1);
        CHECK(d.var.explicit_set == -1);
        CHECK(d.var.explicit_binding == -1);
    }

    TEST_CASE("reas_parse_variable_decl: extra whitespace and a missing semicolon")
    {
        Decl a("  uniform   float   f ;");
        REQUIRE(a.ok);
        CHECK(S(a.var.qualifier) == "uniform");
        CHECK(S(a.var.type) == "float");
        CHECK(S(a.var.name) == "f");

        Decl b("flat out int q");
        REQUIRE(b.ok);
        CHECK(b.var.is_flat);
        CHECK(S(b.var.qualifier) == "out");
        CHECK(S(b.var.type) == "int");
        CHECK(S(b.var.name) == "q");
    }

    TEST_CASE("reas_parse_variable_decl: arrays")
    {
        Decl a("uniform vec4 arr[8];");
        REQUIRE(a.ok);
        CHECK(S(a.var.name) == "arr");
        CHECK(S(a.var.array_size) == "8");

        Decl b("uniform float a[2] ;");
        REQUIRE(b.ok);
        CHECK(S(b.var.name) == "a");
        CHECK(S(b.var.array_size) == "2");

        Decl c("uniform float a [16];");
        REQUIRE(c.ok);
        CHECK(S(c.var.name) == "a");
        CHECK(S(c.var.array_size) == "16");
    }

    TEST_CASE("reas_parse_variable_decl: no qualifier")
    {
        Decl d("vec3 x");
        REQUIRE(d.ok);
        CHECK(d.var.qualifier == nullptr);
        CHECK(S(d.var.type) == "vec3");
        CHECK(S(d.var.name) == "x");
    }

    TEST_CASE("reas_parse_variable_decl: other qualifiers")
    {
        const char *quals[] = {
            "in", "out", "uniform", "attribute", "varying", "centroid", "sample"};

        for (const char *q : quals)
        {
            CAPTURE(q);
            Decl d((std::string(q) + " vec4 v;").c_str());
            REQUIRE(d.ok);
            CHECK(S(d.var.qualifier) == q);
            CHECK(S(d.var.type) == "vec4");
        }
    }

    TEST_CASE("reas_parse_variable_decl: too little to be a declaration")
    {
        Decl empty("");
        CHECK_FALSE(empty.ok);

        Decl blank("   ;  ");
        CHECK_FALSE(blank.ok);

        Decl one("in");
        CHECK_FALSE(one.ok);

        Decl two("in x");
        CHECK_FALSE(two.ok);
    }

    TEST_CASE("reas_parse_variable_decl: does not judge the type, that is the caller's job")
    {
        Decl d("x y");
        REQUIRE(d.ok);
        CHECK(S(d.var.type) == "x");
        CHECK(S(d.var.name) == "y");
        CHECK_FALSE(reas_is_known_glsl_type(d.var.type));
    }
}
