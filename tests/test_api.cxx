
#include "test_common.hpp"

#include <thread>
#include <vector>

using namespace reas_test;

namespace
{

const char *const MINIMAL = R"REAS(
shader Minimal
{
    vertex
    {
        in vec3 aPos;
        void main()
        {
            position = vec4(aPos, 1.0);
        }
    }
    fragment
    {
        out vec4 color;
        void main()
        {
            color = vec4(1.0, 0.0, 0.0, 1.0);
        }
    }
}
)REAS";

} // namespace

TEST_SUITE("api")
{
    TEST_CASE("reas_target_name returns a readable name for every target")
    {
        CHECK(std::string(reas_target_name(REAS_TARGET_OPENGL33)) == "OpenGL 3.3 (GLSL 330 core)");
        CHECK(std::string(reas_target_name(REAS_TARGET_VULKAN)) == "Vulkan (GLSL 450)");
        CHECK(std::string(reas_target_name(REAS_TARGET_HLSL)) == "DirectX (HLSL 5.0)");
    }

    TEST_CASE("reas_target_name: a value outside the known targets is Unknown")
    {
        CHECK(std::string(reas_target_name(static_cast<reas_target_t>(3))) == "Unknown");
    }

    TEST_CASE("target enum values are stable")
    {
        CHECK(REAS_TARGET_OPENGL33 == 0);
        CHECK(REAS_TARGET_VULKAN == 1);
        CHECK(REAS_TARGET_HLSL == 2);
    }

    TEST_CASE("translate_source succeeds for every target")
    {
        const reas_target_t targets[] = {
            REAS_TARGET_OPENGL33, REAS_TARGET_VULKAN, REAS_TARGET_HLSL};

        for (reas_target_t t : targets)
        {
            CAPTURE(reas_target_name(t));
            reas_result_t r = reas_translate_source(MINIMAL, t);

            CHECK(r.ok);
            CHECK(r.error == nullptr);
            REQUIRE(r.name != nullptr);
            CHECK(std::string(r.name) == "Minimal");

            CHECK(r.vertex.ok);
            CHECK(r.vertex.error == nullptr);
            CHECK(r.vertex.source != nullptr);

            CHECK(r.fragment.ok);
            CHECK(r.fragment.error == nullptr);
            CHECK(r.fragment.source != nullptr);

            reas_result_free(&r);
        }
    }

    TEST_CASE("translate_source: output is deterministic")
    {
        for (int t = 0; t < 3; ++t)
        {
            Out a = translate(MINIMAL, static_cast<reas_target_t>(t));
            Out b = translate(MINIMAL, static_cast<reas_target_t>(t));
            CHECK(a.vs == b.vs);
            CHECK(a.fs == b.fs);
        }
    }

    TEST_CASE("translate_source: each target produces its own dialect")
    {
        Out g = gl33(MINIMAL);
        Out v = vulkan(MINIMAL);
        Out h = hlsl(MINIMAL);

        CHECK(starts_with(g.vs, "#version 330 core\n"));
        CHECK(starts_with(g.fs, "#version 330 core\n"));
        CHECK(starts_with(v.vs, "#version 450\n"));
        CHECK(starts_with(v.fs, "#version 450\n"));

        CHECK_FALSE(has(h.vs, "#version"));
        CHECK(has(h.vs, "SV_Position"));
        CHECK(has(h.fs, "SV_Target"));
    }

    TEST_CASE("generated files are credited to REAS and carry no legacy engine names")
    {
        for (int t = 0; t < 3; ++t)
        {
            CAPTURE(reas_target_name(static_cast<reas_target_t>(t)));
            Out o = translate(MINIMAL, static_cast<reas_target_t>(t));
            REQUIRE(o.ok);

            for (const std::string *stage : {&o.vs, &o.fs})
            {
                CHECK(has(*stage, "REAS"));
                CHECK_FALSE(has(*stage, "SEAS"));
                CHECK_FALSE(has(*stage, "Seas"));
                CHECK_FALSE(has(*stage, "SoulEngine"));
            }
        }
    }

    TEST_CASE("translate_source: the shader name ends up in every generated stage")
    {
        const std::string src = shader(std::string(VS_MAIN), std::string(FS_MAIN), "MyCoolShader");

        for (int t = 0; t < 3; ++t)
        {
            Out o = translate(src, static_cast<reas_target_t>(t));
            CHECK(o.name == "MyCoolShader");
            CHECK(has(o.vs, "MyCoolShader"));
            CHECK(has(o.fs, "MyCoolShader"));
        }
    }

    TEST_CASE("translate_source: NULL source is rejected")
    {
        reas_result_t r = reas_translate_source(nullptr, REAS_TARGET_OPENGL33);
        CHECK_FALSE(r.ok);
        REQUIRE(r.error != nullptr);
        CHECK(std::string(r.error) == "Empty source passed to reas_translate_source");
        CHECK(r.name == nullptr);
        CHECK(r.vertex.source == nullptr);
        CHECK(r.fragment.source == nullptr);
        reas_result_free(&r);
    }

    TEST_CASE("translate_source: empty source is rejected")
    {
        reas_result_t r = reas_translate_source("", REAS_TARGET_VULKAN);
        CHECK_FALSE(r.ok);
        REQUIRE(r.error != nullptr);
        CHECK(std::string(r.error) == "Empty source passed to reas_translate_source");
        reas_result_free(&r);
    }

    TEST_CASE("translate_source: parse errors are reported on every target")
    {
        for (int t = 0; t < 3; ++t)
        {
            Out o = translate("this is not a shader", static_cast<reas_target_t>(t));
            CHECK_FALSE(o.ok);
            CHECK(has(o.error, "Expected 'shader' at top level"));
            CHECK(o.vs.empty());
            CHECK(o.fs.empty());
        }
    }

    TEST_CASE("translate_source: parse error mentions the line of the offending token")
    {
        Out o = gl33("\n\n   oops");
        CHECK_FALSE(o.ok);
        CHECK(o.error == "Expected 'shader' at top level (line 3)");
    }

    TEST_CASE("translate_source: a missing shader name is an error")
    {
        Out o = gl33("shader");
        CHECK_FALSE(o.ok);
        CHECK(o.error == "Expected shader name after 'shader'");
    }

    TEST_CASE("translate_source: a stage without a block is an error")
    {
        Out o = gl33("shader S { vertex in vec3 a; }");
        CHECK_FALSE(o.ok);
        CHECK(o.error == "Expected '{' after 'vertex'");
    }

    TEST_CASE("translate_source: a shader with no stages reports both")
    {
        Out o = gl33("shader Empty { }");
        CHECK_FALSE(o.ok);
        CHECK(o.name == "Empty");
        CHECK(has(o.error, "[vertex]"));
        CHECK(has(o.error, "[fragment]"));
        CHECK_FALSE(o.vertex_ok);
        CHECK_FALSE(o.fragment_ok);
    }

    TEST_CASE("translate_source: vertex-only shader keeps the good stage")
    {
        const std::string src =
            "shader V { vertex { in vec3 a; void main() { position = vec4(a, 1.0); } } }";

        for (int t = 0; t < 3; ++t)
        {
            Out o = translate(src, static_cast<reas_target_t>(t));
            CHECK_FALSE(o.ok);
            CHECK(o.name == "V");

            CHECK(o.vertex_ok);
            CHECK_FALSE(o.vs.empty());

            CHECK_FALSE(o.fragment_ok);
            CHECK(o.fs.empty());
            CHECK(has(o.fragment_error, "No fragment stage"));
            CHECK(has(o.error, "[fragment]"));
            CHECK_FALSE(has(o.error, "[vertex]"));
        }
    }

    TEST_CASE("translate_source: fragment-only shader keeps the good stage")
    {
        const std::string src =
            "shader F { fragment { out vec4 color; void main() { color = vec4(1.0); } } }";

        for (int t = 0; t < 3; ++t)
        {
            Out o = translate(src, static_cast<reas_target_t>(t));
            CHECK_FALSE(o.ok);

            CHECK_FALSE(o.vertex_ok);
            CHECK(o.vs.empty());
            CHECK(has(o.vertex_error, "No vertex stage"));
            CHECK(has(o.error, "[vertex]"));

            CHECK(o.fragment_ok);
            CHECK_FALSE(o.fs.empty());
            CHECK_FALSE(has(o.error, "[fragment]"));
        }
    }

    TEST_CASE("translate_source: unknown stages are skipped")
    {
        Out o = gl33("shader S { geometry { void main() { } } vertex { void main() { } } "
                     "fragment { void main() { } } }");
        CHECK(o.ok);
    }

    TEST_CASE("translate_source: a UTF-8 byte order mark is ignored")
    {
        Out o = gl33("\xEF\xBB\xBF"
                     "shader Bom { vertex { void main() { } } fragment { void main() { } } }");
        CHECK(o.ok);
        CHECK(o.name == "Bom");
    }

    TEST_CASE("translate_source: CRLF line endings are accepted")
    {
        const std::string src =
            "shader Crlf\r\n{\r\n    vertex\r\n    {\r\n        in vec3 aPos;\r\n"
            "        void main() { position = vec4(aPos, 1.0); }\r\n    }\r\n"
            "    fragment\r\n    {\r\n        void main() { }\r\n    }\r\n}\r\n";
        Out o = gl33(src);
        CHECK(o.ok);
        CHECK(has(o.vs, "layout(location = 0) in vec3 aPos;"));
    }

    TEST_CASE("translate_source: comments around and inside a shader are ignored")
    {
        const std::string src = "// leading\n/* block\n   comment */\n"
                                "shader C // trailing\n{\n"
                                "    /* stage comment */ vertex { void main() { } }\n"
                                "    fragment { void main() { } } // end\n}\n";
        Out o = gl33(src);
        CHECK(o.ok);
        CHECK(o.name == "C");
    }

    TEST_CASE("translate_file reads a .reas file")
    {
        reas_result_t r =
            reas_translate_file(data_path("basic.reas").c_str(), REAS_TARGET_OPENGL33);
        REQUIRE(r.ok);
        REQUIRE(r.name != nullptr);
        CHECK(std::string(r.name) == "Basic");
        CHECK(has(str(r.vertex.source), "gl_Position"));
        CHECK(has(str(r.fragment.source), "texture(uTex, vUV)"));
        reas_result_free(&r);
    }

    TEST_CASE("translate_file gives the same result as translate_source")
    {
        TempFile f("same.reas", MINIMAL);

        for (int t = 0; t < 3; ++t)
        {
            reas_result_t from_file =
                reas_translate_file(f.path().c_str(), static_cast<reas_target_t>(t));
            Out a = copy_result(from_file);
            Out b = translate(MINIMAL, static_cast<reas_target_t>(t));

            CHECK(a.ok);
            CHECK(a.vs == b.vs);
            CHECK(a.fs == b.fs);
        }
    }

    TEST_CASE("translate_file: a missing file is an error that names the path")
    {
        reas_result_t r = reas_translate_file("/definitely/not/here.reas", REAS_TARGET_VULKAN);
        CHECK_FALSE(r.ok);
        REQUIRE(r.error != nullptr);
        CHECK(std::string(r.error) == "Could not read file: /definitely/not/here.reas");
        CHECK(r.vertex.source == nullptr);
        CHECK(r.fragment.source == nullptr);
        reas_result_free(&r);
    }

    TEST_CASE("translate_file: NULL path is an error")
    {
        reas_result_t r = reas_translate_file(nullptr, REAS_TARGET_HLSL);
        CHECK_FALSE(r.ok);
        REQUIRE(r.error != nullptr);
        CHECK(std::string(r.error) == "Could not read file: (null)");
        reas_result_free(&r);
    }

    TEST_CASE("translate_file: an empty file is rejected as empty source")
    {
        TempFile f("empty.reas", "");
        reas_result_t r = reas_translate_file(f.path().c_str(), REAS_TARGET_OPENGL33);
        CHECK_FALSE(r.ok);
        REQUIRE(r.error != nullptr);
        CHECK(std::string(r.error) == "Empty source passed to reas_translate_source");
        reas_result_free(&r);
    }

    TEST_CASE("translate_file: BOM and CRLF in a file on disk")
    {
        TempFile f("bom_crlf.reas",
                   "\xEF\xBB\xBF"
                   "shader D\r\n{\r\n vertex\r\n {\r\n void main() { }\r\n }\r\n"
                   " fragment\r\n {\r\n void main() { }\r\n }\r\n}\r\n");
        reas_result_t r = reas_translate_file(f.path().c_str(), REAS_TARGET_OPENGL33);
        CHECK(r.ok);
        reas_result_free(&r);
    }

    TEST_CASE("translate_all fills the three targets")
    {
        reas_all_targets_t all = reas_translate_all(MINIMAL);

        CHECK(all.gl33.ok);
        CHECK(all.vulkan.ok);
        CHECK(all.hlsl.ok);

        CHECK(starts_with(str(all.gl33.vertex.source), "#version 330 core"));
        CHECK(starts_with(str(all.vulkan.vertex.source), "#version 450"));
        CHECK(has(str(all.hlsl.vertex.source), "SV_Position"));

        REQUIRE(all.gl33.name != nullptr);
        REQUIRE(all.vulkan.name != nullptr);
        REQUIRE(all.hlsl.name != nullptr);
        CHECK(std::string(all.gl33.name) == "Minimal");
        CHECK(std::string(all.vulkan.name) == "Minimal");
        CHECK(std::string(all.hlsl.name) == "Minimal");

        reas_all_targets_free(&all);
    }

    TEST_CASE("translate_all matches the single-target functions")
    {
        reas_all_targets_t all = reas_translate_all(MINIMAL);
        Out g = gl33(MINIMAL);
        Out v = vulkan(MINIMAL);
        Out h = hlsl(MINIMAL);

        CHECK(str(all.gl33.vertex.source) == g.vs);
        CHECK(str(all.gl33.fragment.source) == g.fs);
        CHECK(str(all.vulkan.vertex.source) == v.vs);
        CHECK(str(all.vulkan.fragment.source) == v.fs);
        CHECK(str(all.hlsl.vertex.source) == h.vs);
        CHECK(str(all.hlsl.fragment.source) == h.fs);

        reas_all_targets_free(&all);
    }

    TEST_CASE("translate_all: empty or NULL source fails every target")
    {
        const char *inputs[] = {nullptr, ""};

        for (const char *in : inputs)
        {
            reas_all_targets_t all = reas_translate_all(in);
            CHECK_FALSE(all.gl33.ok);
            CHECK_FALSE(all.vulkan.ok);
            CHECK_FALSE(all.hlsl.ok);
            REQUIRE(all.gl33.error != nullptr);
            REQUIRE(all.vulkan.error != nullptr);
            REQUIRE(all.hlsl.error != nullptr);
            CHECK(std::string(all.gl33.error) == "Empty source");
            CHECK(std::string(all.vulkan.error) == "Empty source");
            CHECK(std::string(all.hlsl.error) == "Empty source");
            reas_all_targets_free(&all);
        }
    }

    TEST_CASE("translate_all: a parse error fails every target")
    {
        reas_all_targets_t all = reas_translate_all("nonsense");
        CHECK_FALSE(all.gl33.ok);
        CHECK_FALSE(all.vulkan.ok);
        CHECK_FALSE(all.hlsl.ok);
        CHECK(has(str(all.gl33.error), "Expected 'shader'"));
        CHECK(has(str(all.vulkan.error), "Expected 'shader'"));
        CHECK(has(str(all.hlsl.error), "Expected 'shader'"));
        reas_all_targets_free(&all);
    }

    TEST_CASE("free functions accept NULL")
    {
        reas_stage_free(nullptr);
        reas_result_free(nullptr);
        reas_all_targets_free(nullptr);
        CHECK(true);
    }

    TEST_CASE("free functions reset the object so freeing twice is safe")
    {
        reas_result_t r = reas_translate_source(MINIMAL, REAS_TARGET_OPENGL33);
        reas_result_free(&r);

        CHECK(r.vertex.source == nullptr);
        CHECK(r.fragment.source == nullptr);
        CHECK(r.name == nullptr);
        CHECK(r.error == nullptr);
        CHECK_FALSE(r.ok);

        reas_result_free(&r);

        reas_all_targets_t all = reas_translate_all(MINIMAL);
        reas_all_targets_free(&all);
        reas_all_targets_free(&all);

        reas_result_t again = reas_translate_source(MINIMAL, REAS_TARGET_VULKAN);
        reas_stage_free(&again.vertex);
        CHECK(again.vertex.source == nullptr);
        CHECK(again.fragment.source != nullptr);
        reas_stage_free(&again.vertex);
        reas_result_free(&again);
    }

    TEST_CASE("results are independent: freeing one does not touch another")
    {
        reas_result_t a = reas_translate_source(MINIMAL, REAS_TARGET_OPENGL33);
        reas_result_t b = reas_translate_source(MINIMAL, REAS_TARGET_OPENGL33);

        REQUIRE(a.vertex.source != nullptr);
        REQUIRE(b.vertex.source != nullptr);
        CHECK(a.vertex.source != b.vertex.source);

        reas_result_free(&a);
        CHECK(has(str(b.vertex.source), "gl_Position"));
        reas_result_free(&b);
    }

    TEST_CASE("many translations in a row do not interfere")
    {
        for (int i = 0; i < 200; ++i)
        {
            Out o = translate(MINIMAL, static_cast<reas_target_t>(i % 3));
            REQUIRE(o.ok);
        }
    }

    TEST_CASE("long shader source is handled")
    {
        std::string decls;
        for (int i = 0; i < 300; ++i)
            decls += "out float v" + std::to_string(i) + ";\n";

        Out o = gl33(shader_vs(decls));
        REQUIRE(o.ok);
        CHECK(has(o.vs, "out float v0;"));
        CHECK(has(o.vs, "out float v299;"));
    }

#if !defined(__MINGW32__) || defined(_GLIBCXX_HAS_GTHREADS)
    TEST_CASE("translation has no shared state: concurrent calls are independent")
    {
        const Out expected = vulkan(MINIMAL);

        std::vector<std::thread> workers;
        std::vector<int> failures(4, 0);

        for (int w = 0; w < 4; ++w)
        {
            workers.emplace_back(
                [&, w]()
                {
                    for (int i = 0; i < 100; ++i)
                    {
                        reas_result_t r = reas_translate_source(MINIMAL, REAS_TARGET_VULKAN);
                        bool same = r.ok && str(r.vertex.source) == expected.vs &&
                                    str(r.fragment.source) == expected.fs;
                        if (!same)
                            ++failures[w];
                        reas_result_free(&r);
                    }
                });
        }

        for (std::thread &t : workers)
            t.join();

        for (int f : failures)
            CHECK(f == 0);
    }
#endif
}
