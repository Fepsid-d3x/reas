#ifndef REAS_TEST_COMMON_HPP
#define REAS_TEST_COMMON_HPP

// Only reas.h carries its own extern "C" guard, the other headers do not.
extern "C"
{
#include "reas.h"
#include "reas_ast.h"
#include "reas_codegen.h"
#include "reas_str.h"
}

#include "doctest.h"

#include <cstddef>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string>

#ifndef REAS_TEST_DATA_DIR
#define REAS_TEST_DATA_DIR "tests/shaders"
#endif

namespace reas_test
{

// Default stage entry points - used when a test only cares about declarations.
inline const char *const VS_MAIN = "void main() { position = vec4(0.0); }";
inline const char *const FS_MAIN = "void main() { }";

// A translation result copied into std::string so tests never touch ownership.
struct Out
{
    bool ok = false;
    std::string name;
    std::string error;

    bool vertex_ok = false;
    std::string vs;
    std::string vertex_error;

    bool fragment_ok = false;
    std::string fs;
    std::string fragment_error;
};

inline std::string str(const char *s)
{
    return s ? std::string(s) : std::string();
}

inline Out copy_result(reas_result_t &r)
{
    Out o;
    o.ok = r.ok;
    o.name = str(r.name);
    o.error = str(r.error);
    o.vertex_ok = r.vertex.ok;
    o.vs = str(r.vertex.source);
    o.vertex_error = str(r.vertex.error);
    o.fragment_ok = r.fragment.ok;
    o.fs = str(r.fragment.source);
    o.fragment_error = str(r.fragment.error);
    reas_result_free(&r);
    return o;
}

inline Out translate(const std::string &src, reas_target_t target)
{
    reas_result_t r = reas_translate_source(src.c_str(), target);
    return copy_result(r);
}

inline Out gl33(const std::string &src)
{
    return translate(src, REAS_TARGET_OPENGL33);
}

inline Out vulkan(const std::string &src)
{
    return translate(src, REAS_TARGET_VULKAN);
}

inline Out hlsl(const std::string &src)
{
    return translate(src, REAS_TARGET_HLSL);
}

// Builds a complete shader from the inside of its two stages.
// Declarations must be written one per line - that is how the parser reads them.
inline std::string shader(const std::string &vertex_inner,
                          const std::string &fragment_inner,
                          const std::string &name = "T")
{
    std::string s;
    s += "shader " + name + "\n{\n";
    s += "    vertex\n    {\n" + vertex_inner + "\n    }\n";
    s += "    fragment\n    {\n" + fragment_inner + "\n    }\n";
    s += "}\n";
    return s;
}

// Vertex-only / fragment-only convenience: the other stage gets an empty main().
inline std::string shader_vs(const std::string &vertex_decls, const std::string &name = "T")
{
    return shader(vertex_decls + "\n" + VS_MAIN, FS_MAIN, name);
}

inline std::string shader_fs(const std::string &fragment_decls, const std::string &name = "T")
{
    return shader(VS_MAIN, fragment_decls + "\n" + FS_MAIN, name);
}

inline bool has(const std::string &haystack, const std::string &needle)
{
    return haystack.find(needle) != std::string::npos;
}

inline std::size_t count(const std::string &haystack, const std::string &needle)
{
    if (needle.empty())
        return 0;
    std::size_t n = 0;
    for (std::size_t pos = haystack.find(needle); pos != std::string::npos;
         pos = haystack.find(needle, pos + needle.size()))
    {
        ++n;
    }
    return n;
}

inline bool starts_with(const std::string &s, const std::string &prefix)
{
    return s.compare(0, prefix.size(), prefix) == 0;
}

// Position of needle or npos. Handy for "A must come before B" checks.
inline std::size_t where(const std::string &haystack, const std::string &needle)
{
    return haystack.find(needle);
}

// Owns a reas_sb_t for the duration of a test.
struct Builder
{
    reas_sb_t sb;

    Builder()
    {
        reas_sb_init(&sb);
    }

    explicit Builder(const char *initial)
    {
        reas_sb_init(&sb);
        reas_sb_append(&sb, initial);
    }

    ~Builder()
    {
        reas_sb_free(&sb);
    }

    Builder(const Builder &) = delete;
    Builder &operator=(const Builder &) = delete;

    std::string text() const
    {
        return sb.data ? std::string(sb.data, sb.len) : std::string();
    }
};

// Owns a parsed AST.
struct Ast
{
    reas_shader_ast_t ast;

    explicit Ast(const std::string &src) : ast(reas_parse(src.c_str()))
    {
    }

    ~Ast()
    {
        reas_shader_ast_free(&ast);
    }

    Ast(const Ast &) = delete;
    Ast &operator=(const Ast &) = delete;
};

// Parses one declaration line and releases the variable on scope exit.
struct Decl
{
    reas_var_t var;
    bool ok;

    explicit Decl(const char *line)
    {
        ok = reas_parse_variable_decl(line, &var);
    }

    ~Decl()
    {
        reas_var_free(&var);
    }

    Decl(const Decl &) = delete;
    Decl &operator=(const Decl &) = delete;
};

// A temporary file that is removed when the object goes out of scope.
class TempFile
{
  public:
    TempFile(const std::string &name, const std::string &content);
    ~TempFile();

    TempFile(const TempFile &) = delete;
    TempFile &operator=(const TempFile &) = delete;

    const std::string &path() const
    {
        return m_path;
    }

  private:
    std::string m_path;
};

// Path of a file from tests/shaders.
inline std::string data_path(const std::string &file)
{
    return std::string(REAS_TEST_DATA_DIR) + "/" + file;
}

} // namespace reas_test

#endif
