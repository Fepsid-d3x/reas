// String builder, text helpers and file loading from reas_str.h.
#include "test_common.hpp"

#include <climits>

using namespace reas_test;

namespace
{

// Runs a rewriting helper over text and returns the result.
template <typename Fn> std::string rewrite(const char *text, Fn fn)
{
    Builder b(text);
    fn(&b.sb);
    return b.text();
}

} // namespace

TEST_SUITE("str")
{
    TEST_CASE("string builder: starts empty")
    {
        Builder b;
        CHECK(b.sb.data == nullptr);
        CHECK(b.sb.len == 0);
        CHECK(b.sb.cap == 0);
    }

    TEST_CASE("string builder: append, append_c, append_len and append_int")
    {
        Builder b;
        reas_sb_append(&b.sb, "abc");
        reas_sb_append_c(&b.sb, '-');
        reas_sb_append_len(&b.sb, "defgh", 3);
        reas_sb_append_c(&b.sb, '#');
        reas_sb_append_int(&b.sb, 42);

        CHECK(b.text() == "abc-def#42");
        CHECK(b.sb.len == 10);
        CHECK(std::strlen(b.sb.data) == 10);
    }

    TEST_CASE("string builder: the buffer is always NUL-terminated")
    {
        Builder b;
        for (int i = 0; i < 100; ++i)
        {
            reas_sb_append_c(&b.sb, 'x');
            REQUIRE(b.sb.data[b.sb.len] == '\0');
        }
    }

    TEST_CASE("string builder: append_int handles zero, negatives and the int limits")
    {
        Builder b;
        reas_sb_append_int(&b.sb, 0);
        reas_sb_append_c(&b.sb, ' ');
        reas_sb_append_int(&b.sb, -42);
        reas_sb_append_c(&b.sb, ' ');
        reas_sb_append_int(&b.sb, INT_MAX);
        reas_sb_append_c(&b.sb, ' ');
        reas_sb_append_int(&b.sb, INT_MIN);

        CHECK(b.text() == "0 -42 2147483647 -2147483648");
    }

    TEST_CASE("string builder: NULL and empty appends change nothing")
    {
        Builder b("keep");
        reas_sb_append(&b.sb, nullptr);
        reas_sb_append_len(&b.sb, nullptr, 5);
        reas_sb_append_len(&b.sb, "ignored", 0);
        reas_sb_append(&b.sb, "");

        CHECK(b.text() == "keep");
    }

    TEST_CASE("string builder: appending to an empty builder with nothing leaves it empty")
    {
        Builder b;
        reas_sb_append(&b.sb, "");
        CHECK(b.sb.data == nullptr);
        CHECK(b.sb.len == 0);
    }

    TEST_CASE("string builder: grows on demand")
    {
        Builder b;
        std::string expected;
        for (int i = 0; i < 5000; ++i)
        {
            reas_sb_append(&b.sb, "0123456789");
            expected += "0123456789";
        }

        CHECK(b.sb.len == 50000);
        CHECK(b.text() == expected);
    }

    TEST_CASE("string builder: a single huge append")
    {
        Builder b;
        const std::string big(1 << 20, 'z');
        reas_sb_append_len(&b.sb, big.data(), big.size());
        CHECK(b.sb.len == big.size());
        CHECK(b.text() == big);
    }

    TEST_CASE("string builder: init_cap reserves at least 16 bytes")
    {
        reas_sb_t sb;

        reas_sb_init_cap(&sb, 4);
        REQUIRE(sb.data != nullptr);
        CHECK(sb.cap >= 16);
        CHECK(sb.len == 0);
        CHECK(sb.data[0] == '\0');
        reas_sb_free(&sb);

        reas_sb_init_cap(&sb, 1000);
        REQUIRE(sb.data != nullptr);
        CHECK(sb.cap == 1000);
        reas_sb_append(&sb, "ok");
        CHECK(std::string(sb.data) == "ok");
        reas_sb_free(&sb);
    }

    TEST_CASE("string builder: clear keeps the buffer but drops the text")
    {
        Builder b("hello");
        reas_sb_clear(&b.sb);
        CHECK(b.sb.len == 0);
        CHECK(std::string(b.sb.data).empty());

        reas_sb_append(&b.sb, "again");
        CHECK(b.text() == "again");
    }

    TEST_CASE("string builder: clear on a never-used builder is safe")
    {
        Builder b;
        reas_sb_clear(&b.sb);
        CHECK(b.sb.len == 0);
    }

    TEST_CASE("string builder: free resets the builder so it can be reused")
    {
        reas_sb_t sb;
        reas_sb_init(&sb);
        reas_sb_append(&sb, "first");
        reas_sb_free(&sb);

        CHECK(sb.data == nullptr);
        CHECK(sb.len == 0);
        CHECK(sb.cap == 0);

        reas_sb_append(&sb, "second");
        CHECK(std::string(sb.data) == "second");
        reas_sb_free(&sb);
        reas_sb_free(&sb);
    }

    TEST_CASE("string builder: detach hands over the buffer and resets the builder")
    {
        reas_sb_t sb;
        reas_sb_init(&sb);
        reas_sb_append(&sb, "payload");

        char *out = reas_sb_detach(&sb);
        REQUIRE(out != nullptr);
        CHECK(std::string(out) == "payload");
        CHECK(sb.data == nullptr);
        CHECK(sb.len == 0);
        CHECK(sb.cap == 0);

        reas_sb_append(&sb, "next");
        CHECK(std::string(sb.data) == "next");

        reas_sb_free(&sb);
        std::free(out);
    }

    TEST_CASE("string builder: detaching an empty builder gives an empty string")
    {
        reas_sb_t sb;
        reas_sb_init(&sb);

        char *out = reas_sb_detach(&sb);
        REQUIRE(out != nullptr);
        CHECK(std::string(out).empty());
        std::free(out);
    }

    TEST_CASE("reas_strdup and reas_strndup")
    {
        char *a = reas_strdup("hello");
        REQUIRE(a != nullptr);
        CHECK(std::string(a) == "hello");
        std::free(a);

        char *b = reas_strdup("");
        REQUIRE(b != nullptr);
        CHECK(std::string(b).empty());
        std::free(b);

        char *c = reas_strndup("hello world", 5);
        REQUIRE(c != nullptr);
        CHECK(std::string(c) == "hello");
        std::free(c);

        char *d = reas_strndup("abc", 0);
        REQUIRE(d != nullptr);
        CHECK(std::string(d).empty());
        std::free(d);

        CHECK(reas_strdup(nullptr) == nullptr);
        CHECK(reas_strndup(nullptr, 3) == nullptr);
    }

    TEST_CASE("reas_trim_dup")
    {
        struct Case
        {
            const char *in;
            const char *out;
        };

        const Case cases[] = {{"  hi  ", "hi"},
                              {"hi", "hi"},
                              {"\t\n hi there \r\n", "hi there"},
                              {"   ", ""},
                              {"", ""},
                              {"  a  b  ", "a  b"}};

        for (const Case &c : cases)
        {
            CAPTURE(c.in);
            char *t = reas_trim_dup(c.in, std::strlen(c.in));
            REQUIRE(t != nullptr);
            CHECK(std::string(t) == c.out);
            std::free(t);
        }
    }

    TEST_CASE("reas_trim_dup honours the length argument")
    {
        char *t = reas_trim_dup("  keep   drop", 6);
        REQUIRE(t != nullptr);
        CHECK(std::string(t) == "keep");
        std::free(t);
    }

    TEST_CASE("reas_trim_dup of NULL is an empty string")
    {
        char *t = reas_trim_dup(nullptr, 10);
        REQUIRE(t != nullptr);
        CHECK(std::string(t).empty());
        std::free(t);
    }

    TEST_CASE("reas_starts_with")
    {
        CHECK(reas_starts_with("uniform float x", "uniform "));
        CHECK(reas_starts_with("abc", "abc"));
        CHECK(reas_starts_with("abc", ""));
        CHECK(reas_starts_with("", ""));

        CHECK_FALSE(reas_starts_with("abc", "abcd"));
        CHECK_FALSE(reas_starts_with("abc", "b"));
        CHECK_FALSE(reas_starts_with("Uniform", "uniform"));
        CHECK_FALSE(reas_starts_with(nullptr, "a"));
        CHECK_FALSE(reas_starts_with("a", nullptr));
    }

    TEST_CASE("reas_is_ident_char")
    {
        for (char c = 'a'; c <= 'z'; ++c)
            CHECK(reas_is_ident_char(c));
        for (char c = 'A'; c <= 'Z'; ++c)
            CHECK(reas_is_ident_char(c));
        for (char c = '0'; c <= '9'; ++c)
            CHECK(reas_is_ident_char(c));
        CHECK(reas_is_ident_char('_'));

        const char not_ident[] = {
            ' ', '.', '-', '+', '(', ')', ';', ',', '[', ']', '\n', '\t', '='};
        for (char c : not_ident)
            CHECK_FALSE(reas_is_ident_char(c));
    }

    TEST_CASE("reas_replace_all: every occurrence is replaced")
    {
        CHECK(rewrite("mix(a, b) + mix(c, d)",
                      [](reas_sb_t *sb)
                      { reas_replace_all(sb, "mix(", "lerp("); }) == "lerp(a, b) + lerp(c, d)");
    }

    TEST_CASE("reas_replace_all: replacement may be longer, shorter or empty")
    {
        CHECK(rewrite("a.b.c", [](reas_sb_t *sb) { reas_replace_all(sb, ".", "::"); }) ==
              "a::b::c");
        CHECK(rewrite("aaaa", [](reas_sb_t *sb) { reas_replace_all(sb, "aa", "b"); }) == "bb");
        CHECK(rewrite("a-b-c", [](reas_sb_t *sb) { reas_replace_all(sb, "-", ""); }) == "abc");
        CHECK(rewrite("a-b-c", [](reas_sb_t *sb) { reas_replace_all(sb, "-", nullptr); }) == "abc");
    }

    TEST_CASE("reas_replace_all: nothing to do")
    {
        CHECK(rewrite("unchanged", [](reas_sb_t *sb) { reas_replace_all(sb, "zzz", "y"); }) ==
              "unchanged");
        CHECK(rewrite("unchanged", [](reas_sb_t *sb) { reas_replace_all(sb, "", "y"); }) ==
              "unchanged");
        CHECK(rewrite("unchanged", [](reas_sb_t *sb) { reas_replace_all(sb, nullptr, "y"); }) ==
              "unchanged");

        reas_sb_t empty;
        reas_sb_init(&empty);
        reas_replace_all(&empty, "a", "b");
        CHECK(empty.data == nullptr);
    }

    TEST_CASE("reas_replace_all: a replacement is not scanned again")
    {
        CHECK(rewrite("a", [](reas_sb_t *sb) { reas_replace_all(sb, "a", "aa"); }) == "aa");
    }

    TEST_CASE("reas_replace_all: updates the builder length")
    {
        Builder b("x.y");
        reas_replace_all(&b.sb, ".", "....");
        CHECK(b.sb.len == 6);
        CHECK(std::strlen(b.sb.data) == 6);
    }

    TEST_CASE("reas_replace_word: only whole words are replaced")
    {
        const std::string r =
            rewrite("color colorful mycolor color_x x.color color",
                    [](reas_sb_t *sb) { reas_replace_word(sb, "color", "output.color"); });

        CHECK(r == "output.color colorful mycolor color_x x.output.color output.color");
    }

    TEST_CASE("reas_replace_word: boundaries at the start and the end of the text")
    {
        CHECK(rewrite("id", [](reas_sb_t *sb) { reas_replace_word(sb, "id", "ID"); }) == "ID");
        CHECK(rewrite("id+id", [](reas_sb_t *sb) { reas_replace_word(sb, "id", "ID"); }) ==
              "ID+ID");
        CHECK(rewrite("(id)", [](reas_sb_t *sb) { reas_replace_word(sb, "id", "ID"); }) == "(ID)");
        CHECK(rewrite("valid", [](reas_sb_t *sb) { reas_replace_word(sb, "id", "ID"); }) ==
              "valid");
        CHECK(rewrite("idle", [](reas_sb_t *sb) { reas_replace_word(sb, "id", "ID"); }) == "idle");
        CHECK(rewrite("id2", [](reas_sb_t *sb) { reas_replace_word(sb, "id", "ID"); }) == "id2");
    }

    TEST_CASE("reas_replace_word: digits and underscores belong to a word")
    {
        CHECK(rewrite("a_b a_bc _a_b a_b_ a_b1 a_b",
                      [](reas_sb_t *sb)
                      { reas_replace_word(sb, "a_b", "X"); }) == "X a_bc _a_b a_b_ a_b1 X");
    }

    TEST_CASE("reas_replace_word: removal and no-ops")
    {
        CHECK(rewrite("a b a", [](reas_sb_t *sb) { reas_replace_word(sb, "a", ""); }) == " b ");
        CHECK(rewrite("a b a", [](reas_sb_t *sb) { reas_replace_word(sb, "a", nullptr); }) ==
              " b ");
        CHECK(rewrite("a b", [](reas_sb_t *sb) { reas_replace_word(sb, "zz", "y"); }) == "a b");
        CHECK(rewrite("a b", [](reas_sb_t *sb) { reas_replace_word(sb, "", "y"); }) == "a b");
    }

    TEST_CASE("reas_replace_assignment_alias: plain assignments are rewritten")
    {
        auto run = [](const char *text)
        {
            return rewrite(text,
                           [](reas_sb_t *sb)
                           { reas_replace_assignment_alias(sb, "position", "gl_Position"); });
        };

        CHECK(run("position = a;") == "gl_Position = a;");
        CHECK(run("position=a;") == "gl_Position=a;");
        CHECK(run("position   =   a;") == "gl_Position   =   a;");
        CHECK(run("position\n= a;") == "gl_Position\n= a;");
        CHECK(run("{ position = a; }") == "{ gl_Position = a; }");
        CHECK(run("position = a; position = b;") == "gl_Position = a; gl_Position = b;");
    }

    TEST_CASE("reas_replace_assignment_alias: anything that is not a plain assignment stays")
    {
        auto run = [](const char *text)
        {
            return rewrite(text,
                           [](reas_sb_t *sb)
                           { reas_replace_assignment_alias(sb, "position", "gl_Position"); });
        };

        CHECK(run("position == a") == "position == a");
        CHECK(run("a = position;") == "a = position;");
        CHECK(run("position += a;") == "position += a;");
        CHECK(run("position.xy = a;") == "position.xy = a;");
        CHECK(run("position[0] = a;") == "position[0] = a;");
        CHECK(run("myposition = a;") == "myposition = a;");
        CHECK(run("positions = a;") == "positions = a;");
        CHECK(run("position_x = a;") == "position_x = a;");
        CHECK(run("x.position = a;") == "x.position = a;");
        CHECK(run("f(position);") == "f(position);");
    }

    TEST_CASE("reas_replace_assignment_alias: no alias, no change")
    {
        CHECK(rewrite("nothing here",
                      [](reas_sb_t *sb)
                      { reas_replace_assignment_alias(sb, "color", "outColor"); }) ==
              "nothing here");
        CHECK(rewrite("color = 1;",
                      [](reas_sb_t *sb)
                      { reas_replace_assignment_alias(sb, "", "outColor"); }) == "color = 1;");
    }

    TEST_CASE("reas_replace_assignment_alias: the alias may map to any identifier")
    {
        CHECK(rewrite("color = vec4(1.0);",
                      [](reas_sb_t *sb)
                      { reas_replace_assignment_alias(sb, "color", "fragColor"); }) ==
              "fragColor = vec4(1.0);");
    }

    TEST_CASE("reas_load_file: reads a file byte for byte")
    {
        const std::string content = "line one\r\nline two\n\ttabbed\n";
        TempFile f("load.txt", content);

        char *text = reas_load_file(f.path().c_str());
        REQUIRE(text != nullptr);
        CHECK(std::string(text) == content);
        std::free(text);
    }

    TEST_CASE("reas_load_file: non-ASCII bytes survive")
    {
        const std::string content = "caf\xC3\xA9 \xE2\x80\x94 \xD1\x82\xD0\xB5\xD1\x81\xD1\x82";
        TempFile f("utf8.txt", content);

        char *text = reas_load_file(f.path().c_str());
        REQUIRE(text != nullptr);
        CHECK(std::string(text) == content);
        std::free(text);
    }

    TEST_CASE("reas_load_file: an empty file is an empty string, not NULL")
    {
        TempFile f("zero.txt", "");

        char *text = reas_load_file(f.path().c_str());
        REQUIRE(text != nullptr);
        CHECK(std::string(text).empty());
        std::free(text);
    }

    TEST_CASE("reas_load_file: a large file")
    {
        std::string content;
        content.reserve(2 * 1024 * 1024);
        for (int i = 0; i < 200000; ++i)
            content += "0123456789";
        content += "END";

        TempFile f("large.txt", content);

        char *text = reas_load_file(f.path().c_str());
        REQUIRE(text != nullptr);
        CHECK(std::strlen(text) == content.size());
        CHECK(std::string(text + content.size() - 3) == "END");
        std::free(text);
    }

    TEST_CASE("reas_load_file: missing file and NULL path give NULL")
    {
        CHECK(reas_load_file("/definitely/not/here.txt") == nullptr);
        CHECK(reas_load_file(nullptr) == nullptr);
    }
}
