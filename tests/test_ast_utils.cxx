// Type helpers declared in reas_ast.h.
#include "test_common.hpp"

using namespace reas_test;

TEST_SUITE("ast-utils")
{
    TEST_CASE("reas_is_known_glsl_type: scalars, vectors and matrices")
    {
        const char *known[] = {"float",  "int",    "uint",   "bool",   "double", "vec2",   "vec3",
                               "vec4",   "ivec2",  "ivec3",  "ivec4",  "uvec2",  "uvec3",  "uvec4",
                               "bvec2",  "bvec3",  "bvec4",  "dvec2",  "dvec3",  "dvec4",  "mat2",
                               "mat3",   "mat4",   "mat2x2", "mat2x3", "mat2x4", "mat3x2", "mat3x3",
                               "mat3x4", "mat4x2", "mat4x3", "mat4x4"};

        for (const char *t : known)
        {
            CAPTURE(t);
            CHECK(reas_is_known_glsl_type(t));
        }
    }

    TEST_CASE("reas_is_known_glsl_type: sampler types")
    {
        const char *known[] = {"sampler2D",
                               "sampler2DArray",
                               "samplerCube",
                               "sampler2DShadow",
                               "samplerCubeArray",
                               "sampler3D",
                               "sampler2DMS",
                               "usampler2D",
                               "isampler2D"};

        for (const char *t : known)
        {
            CAPTURE(t);
            CHECK(reas_is_known_glsl_type(t));
        }
    }

    TEST_CASE("reas_is_known_glsl_type: everything else is unknown")
    {
        CHECK_FALSE(reas_is_known_glsl_type(nullptr));
        CHECK_FALSE(reas_is_known_glsl_type(""));
        CHECK_FALSE(reas_is_known_glsl_type("void"));
        CHECK_FALSE(reas_is_known_glsl_type("Light"));
        CHECK_FALSE(reas_is_known_glsl_type("vec5"));
        CHECK_FALSE(reas_is_known_glsl_type("Vec4"));
        CHECK_FALSE(reas_is_known_glsl_type("float4"));
        CHECK_FALSE(reas_is_known_glsl_type("sampler1D"));
        CHECK_FALSE(reas_is_known_glsl_type("in"));
    }

    TEST_CASE("reas_is_sampler_type")
    {
        CHECK(reas_is_sampler_type("sampler2D"));
        CHECK(reas_is_sampler_type("sampler2DArray"));
        CHECK(reas_is_sampler_type("samplerCube"));
        CHECK(reas_is_sampler_type("sampler3D"));
        CHECK(reas_is_sampler_type("sampler2DShadow"));

        CHECK(reas_is_sampler_type("usampler2D"));
        CHECK(reas_is_sampler_type("isampler2D"));
        CHECK(reas_is_sampler_type("usampler3D"));

        CHECK_FALSE(reas_is_sampler_type(nullptr));
        CHECK_FALSE(reas_is_sampler_type(""));
        CHECK_FALSE(reas_is_sampler_type("vec4"));
        CHECK_FALSE(reas_is_sampler_type("mat4"));
        CHECK_FALSE(reas_is_sampler_type("float"));
    }

    TEST_CASE("reas_location_slots_for: matrices take one slot per column")
    {
        CHECK(reas_location_slots_for("mat2") == 2);
        CHECK(reas_location_slots_for("mat2x2") == 2);
        CHECK(reas_location_slots_for("mat2x3") == 2);
        CHECK(reas_location_slots_for("mat2x4") == 2);

        CHECK(reas_location_slots_for("mat3") == 3);
        CHECK(reas_location_slots_for("mat3x2") == 3);
        CHECK(reas_location_slots_for("mat3x3") == 3);
        CHECK(reas_location_slots_for("mat3x4") == 3);

        CHECK(reas_location_slots_for("mat4") == 4);
        CHECK(reas_location_slots_for("mat4x2") == 4);
        CHECK(reas_location_slots_for("mat4x3") == 4);
        CHECK(reas_location_slots_for("mat4x4") == 4);
    }

    TEST_CASE("reas_location_slots_for: everything else takes one slot")
    {
        CHECK(reas_location_slots_for("float") == 1);
        CHECK(reas_location_slots_for("int") == 1);
        CHECK(reas_location_slots_for("vec2") == 1);
        CHECK(reas_location_slots_for("vec3") == 1);
        CHECK(reas_location_slots_for("vec4") == 1);
        CHECK(reas_location_slots_for("ivec4") == 1);
        CHECK(reas_location_slots_for("Anything") == 1);
        CHECK(reas_location_slots_for(nullptr) == 1);
    }

    TEST_CASE("reas_glsl_scalar_pc_size: push constant size of a type")
    {
        CHECK(reas_glsl_scalar_pc_size("float") == 4);
        CHECK(reas_glsl_scalar_pc_size("int") == 4);
        CHECK(reas_glsl_scalar_pc_size("uint") == 4);
        CHECK(reas_glsl_scalar_pc_size("bool") == 4);

        CHECK(reas_glsl_scalar_pc_size("vec2") == 8);
        CHECK(reas_glsl_scalar_pc_size("ivec2") == 8);
        CHECK(reas_glsl_scalar_pc_size("uvec2") == 8);

        CHECK(reas_glsl_scalar_pc_size("vec3") == 16);
        CHECK(reas_glsl_scalar_pc_size("ivec3") == 16);
        CHECK(reas_glsl_scalar_pc_size("uvec3") == 16);

        CHECK(reas_glsl_scalar_pc_size("vec4") == 16);
        CHECK(reas_glsl_scalar_pc_size("ivec4") == 16);
        CHECK(reas_glsl_scalar_pc_size("uvec4") == 16);

        CHECK(reas_glsl_scalar_pc_size("mat2") == 32);
        CHECK(reas_glsl_scalar_pc_size("mat3") == 48);
        CHECK(reas_glsl_scalar_pc_size("mat4") == 64);
    }

    TEST_CASE("reas_glsl_scalar_pc_size: unknown types are budgeted as one vec4")
    {
        CHECK(reas_glsl_scalar_pc_size(nullptr) == 16);
        CHECK(reas_glsl_scalar_pc_size("Light") == 16);
    }

    TEST_CASE("reas_glsl_sampler_to_hlsl")
    {
        CHECK(std::string(reas_glsl_sampler_to_hlsl("sampler2D")) == "Texture2D");
        CHECK(std::string(reas_glsl_sampler_to_hlsl("sampler2DArray")) == "Texture2DArray");
        CHECK(std::string(reas_glsl_sampler_to_hlsl("samplerCube")) == "TextureCube");
        CHECK(std::string(reas_glsl_sampler_to_hlsl("sampler2DShadow")) == "Texture2D");
        CHECK(std::string(reas_glsl_sampler_to_hlsl("samplerCubeArray")) == "TextureCubeArray");
        CHECK(std::string(reas_glsl_sampler_to_hlsl("sampler3D")) == "Texture3D");
    }

    TEST_CASE("reas_glsl_sampler_to_hlsl: unknown and NULL fall back to Texture2D")
    {
        CHECK(std::string(reas_glsl_sampler_to_hlsl(nullptr)) == "Texture2D");
        CHECK(std::string(reas_glsl_sampler_to_hlsl("sampler2DMS")) == "Texture2D");
        CHECK(std::string(reas_glsl_sampler_to_hlsl("whatever")) == "Texture2D");
    }

    TEST_CASE("reas_glsl_type_to_hlsl: vectors")
    {
        CHECK(std::string(reas_glsl_type_to_hlsl("vec2")) == "float2");
        CHECK(std::string(reas_glsl_type_to_hlsl("vec3")) == "float3");
        CHECK(std::string(reas_glsl_type_to_hlsl("vec4")) == "float4");
        CHECK(std::string(reas_glsl_type_to_hlsl("ivec2")) == "int2");
        CHECK(std::string(reas_glsl_type_to_hlsl("ivec3")) == "int3");
        CHECK(std::string(reas_glsl_type_to_hlsl("ivec4")) == "int4");
    }

    TEST_CASE("reas_glsl_type_to_hlsl: matrices")
    {
        CHECK(std::string(reas_glsl_type_to_hlsl("mat2")) == "float2x2");
        CHECK(std::string(reas_glsl_type_to_hlsl("mat3")) == "float3x3");
        CHECK(std::string(reas_glsl_type_to_hlsl("mat4")) == "float4x4");
    }

    TEST_CASE("reas_glsl_type_to_hlsl: unsigned, boolean and double vectors")
    {
        CHECK(std::string(reas_glsl_type_to_hlsl("uvec2")) == "uint2");
        CHECK(std::string(reas_glsl_type_to_hlsl("uvec3")) == "uint3");
        CHECK(std::string(reas_glsl_type_to_hlsl("uvec4")) == "uint4");
        CHECK(std::string(reas_glsl_type_to_hlsl("bvec2")) == "bool2");
        CHECK(std::string(reas_glsl_type_to_hlsl("bvec3")) == "bool3");
        CHECK(std::string(reas_glsl_type_to_hlsl("bvec4")) == "bool4");
        CHECK(std::string(reas_glsl_type_to_hlsl("dvec2")) == "double2");
        CHECK(std::string(reas_glsl_type_to_hlsl("dvec3")) == "double3");
        CHECK(std::string(reas_glsl_type_to_hlsl("dvec4")) == "double4");
        CHECK(std::string(reas_glsl_type_to_hlsl("double")) == "double");
    }

    TEST_CASE("reas_glsl_type_to_hlsl: matCxR maps to floatCxR (HLSL code holds the transpose)")
    {
        CHECK(std::string(reas_glsl_type_to_hlsl("mat2x2")) == "float2x2");
        CHECK(std::string(reas_glsl_type_to_hlsl("mat3x3")) == "float3x3");
        CHECK(std::string(reas_glsl_type_to_hlsl("mat4x4")) == "float4x4");
        CHECK(std::string(reas_glsl_type_to_hlsl("mat2x3")) == "float2x3");
        CHECK(std::string(reas_glsl_type_to_hlsl("mat2x4")) == "float2x4");
        CHECK(std::string(reas_glsl_type_to_hlsl("mat3x2")) == "float3x2");
        CHECK(std::string(reas_glsl_type_to_hlsl("mat3x4")) == "float3x4");
        CHECK(std::string(reas_glsl_type_to_hlsl("mat4x2")) == "float4x2");
        CHECK(std::string(reas_glsl_type_to_hlsl("mat4x3")) == "float4x3");
    }

    TEST_CASE("reas_glsl_type_to_hlsl: things that look like matrices but are not")
    {
        CHECK(std::string(reas_glsl_type_to_hlsl("mat5x2")) == "mat5x2");
        CHECK(std::string(reas_glsl_type_to_hlsl("mat2x")) == "mat2x");
        CHECK(std::string(reas_glsl_type_to_hlsl("matrix")) == "matrix");
    }

    TEST_CASE("reas_glsl_sampler_to_hlsl: integer samplers are typed textures")
    {
        CHECK(std::string(reas_glsl_sampler_to_hlsl("usampler2D")) == "Texture2D<uint4>");
        CHECK(std::string(reas_glsl_sampler_to_hlsl("isampler2D")) == "Texture2D<int4>");
        CHECK(std::string(reas_glsl_sampler_to_hlsl("usampler2DArray")) == "Texture2DArray<uint4>");
        CHECK(std::string(reas_glsl_sampler_to_hlsl("isampler3D")) == "Texture3D<int4>");
        CHECK(std::string(reas_glsl_sampler_to_hlsl("usamplerCube")) == "TextureCube<uint4>");
        CHECK(std::string(reas_glsl_type_to_hlsl("usampler2D")) == "Texture2D<uint4>");
    }

    TEST_CASE("reas_glsl_type_to_hlsl: scalars are kept")
    {
        CHECK(std::string(reas_glsl_type_to_hlsl("float")) == "float");
        CHECK(std::string(reas_glsl_type_to_hlsl("int")) == "int");
        CHECK(std::string(reas_glsl_type_to_hlsl("uint")) == "uint");
        CHECK(std::string(reas_glsl_type_to_hlsl("bool")) == "bool");
    }

    TEST_CASE("reas_glsl_type_to_hlsl: samplers map to texture types")
    {
        CHECK(std::string(reas_glsl_type_to_hlsl("sampler2D")) == "Texture2D");
        CHECK(std::string(reas_glsl_type_to_hlsl("samplerCube")) == "TextureCube");
        CHECK(std::string(reas_glsl_type_to_hlsl("sampler3D")) == "Texture3D");
    }

    TEST_CASE("reas_glsl_type_to_hlsl: NULL gives an empty string, unknown names pass through")
    {
        CHECK(std::string(reas_glsl_type_to_hlsl(nullptr)).empty());
        CHECK(std::string(reas_glsl_type_to_hlsl("Light")) == "Light");
    }

    TEST_CASE("reas_shader_ast_init zeroes the structure")
    {
        reas_shader_ast_t ast;
        std::memset(&ast, 0xAB, sizeof(ast));
        reas_shader_ast_init(&ast);

        CHECK(ast.name == nullptr);
        CHECK(ast.parse_error == nullptr);
        CHECK_FALSE(ast.vertex.present);
        CHECK_FALSE(ast.fragment.present);
        CHECK(ast.vertex.var_count == 0);
        CHECK(ast.fragment.ubo_count == 0);
        CHECK(ast.vertex.body == nullptr);
        CHECK(ast.vertex.raw_code == nullptr);
    }
}
