#pragma once

#include <cstdlib>
#include <cstring>
#include <cstdint>

namespace nargparse {
    enum argument_type {
        kFlagArg,
        kIntArg,
        kFloatArg,
        kCstrArg,
    };

    enum nargs_required_t {
        kNargsRequired,
        kNargsOptional,
        kNargsOneOrMore,
        kNargsZeroOrMore
    };

    #define NARGS_ANY_TYPE_ARG_FIELDS(name, type)              \
    struct name {                                        \
        bool (*predicate)(const type& elem) = nullptr;   \
        type* dest = nullptr;                            \
        type* repeated_arr = nullptr;                    \
        type default_val;                                \
    };

    NARGS_ANY_TYPE_ARG_FIELDS(FlagArg, bool)
    NARGS_ANY_TYPE_ARG_FIELDS(IntArg, int)
    NARGS_ANY_TYPE_ARG_FIELDS(FloatArg, float)
    struct CstrArg {
        bool (*predicate)(const char* const& elem);
        char* dest;
        char** repeated_arr;
        size_t max_size;
    };
    
    struct AnyArgument {
        const char* short_name = nullptr;
        const char* long_name = nullptr;
        const char* description;
        const char* predicate_msg = nullptr;
        argument_type arg_type;
        nargs_required_t is_required = kNargsOptional;
        size_t repeated_cnt = 0;
        union {
            FlagArg _Flag;
            IntArg _Int;
            FloatArg _Float;
            CstrArg _Cstr;
        };
    };

    struct AnyArgumentsArray {
        size_t args_cnt = 0;
        size_t args_capacity = 1;
        AnyArgument* arr;
    };

    void InitializeArr(AnyArgumentsArray& arr);
    void ReallocateArr(AnyArgumentsArray& arr);
    void AddElementToArr(AnyArgumentsArray& arr, AnyArgument& elem);
    void FreeArr(AnyArgumentsArray& arr);

    struct ArgumentParser {
        const char* name;
        size_t max_arg_len;
        AnyArgumentsArray arguments;
        bool print_help = false;
    };

    ArgumentParser CreateParser(const char* name, size_t max_arg_len = SIZE_MAX);
    void FreeParser(ArgumentParser& parser);

    inline bool IsPositionalArg(const AnyArgument& arg) {
        return arg.short_name == nullptr &&
               arg.long_name  == nullptr;
    }

    inline bool IsMultipleArg(const AnyArgument& arg) {
        return arg.is_required == kNargsOneOrMore ||
               arg.is_required == kNargsZeroOrMore;
    }

    inline bool IsRequiredArg(const AnyArgument& arg) {
        return arg.is_required == kNargsRequired ||
               arg.is_required == kNargsOneOrMore;
    }

    void AddFlag(
        ArgumentParser& parser,
        const char* short_name,
        const char* long_name,
        bool* destination,
        const char* description,
        bool default_value = false
    );

    #define NARGS_ADD_ARG_H(type, ref_type)               \
    void AddArgument(                                           \
        ArgumentParser& parser,                                 \
        const char* short_name,                                 \
        const char* long_name,                                  \
        type* destination,                                      \
        const char* description,                                \
        nargs_required_t is_required = kNargsRequired,          \
        bool (*predicate)(ref_type val) = nullptr,              \
        const char* predicate_msg = nullptr                     \
    );                                                          \
    void AddArgument(                                           \
        ArgumentParser& parser,                                 \
        type* destination,                                      \
        const char* description,                                \
        nargs_required_t is_required = kNargsRequired,          \
        bool (*predicate)(ref_type val) = nullptr,              \
        const char* predicate_msg = nullptr                     \
    );

    NARGS_ADD_ARG_H(int, const int&)
    NARGS_ADD_ARG_H(float, const float&)
    NARGS_ADD_ARG_H(void, const char* const&)

    bool Parse(ArgumentParser& parser, size_t argc, const char* const* argv);

    size_t GetRepeatedCount(const ArgumentParser& parser, const char* arg_descr);
    
    #define NARGS_GET_ANY_REPEATED_H(type)      \
    bool GetRepeated(                           \
        const ArgumentParser& parser,           \
        const char* arg_descr,                  \
        size_t index,                           \
        type* val                               \
    );

    NARGS_GET_ANY_REPEATED_H(int);
    NARGS_GET_ANY_REPEATED_H(float);
    NARGS_GET_ANY_REPEATED_H(const char*);

    void AddHelp(ArgumentParser& parser);
    void PrintHelp(ArgumentParser& parser);
} // namespace nargparse