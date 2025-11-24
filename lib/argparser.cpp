#include "argparser.h"
#include <cstring>
#include <cstdlib>
#include <iostream>

namespace nargparse {
    void InitializeArr(AnyArgumentsArray& arr) {
        arr.arr = (AnyArgument*)malloc(arr.args_capacity * 
                                             sizeof(AnyArgument));
        if (arr.arr == nullptr) {
            std::cerr << "WARNING: no memory for parser arguments\n";
        }
    }

    void ReallocateArr(AnyArgumentsArray& arr) {
        arr.arr = (AnyArgument*)realloc(
            arr.arr,
            arr.args_capacity * sizeof(AnyArgument)
        );
        if (arr.arr == nullptr) {
            std::cerr << "WARNING: no memory for parser arguments (capacity = "
                      << arr.args_capacity << "\n";
        }
    }

    void AddElementToArr(AnyArgumentsArray& arr, AnyArgument& elem) {
        if (arr.args_cnt == arr.args_capacity) {
            arr.args_capacity *= 2;
            ReallocateArr(arr);
        }
        arr.arr[arr.args_cnt++] = elem;
    }

    void FreeArr(AnyArgumentsArray& arr) {
        for (size_t i = 0; i < arr.args_cnt; ++i) {
            AnyArgument& arg = arr.arr[i];
            switch (arg.arg_type) {
                case kIntArg: {
                    if (arg._Int.repeated_arr != nullptr)
                        free(arg._Int.repeated_arr);
                    break;
                }
                case kFloatArg: {
                    if (arg._Float.repeated_arr != nullptr)
                        free(arg._Float.repeated_arr);
                    break;
                }
                case kCstrArg: {
                    if (arg._Cstr.repeated_arr != nullptr) {
                        for (size_t j = 0; j < arg.repeated_cnt; ++j)
                            free(arg._Cstr.repeated_arr[j]);
                        free(arg._Cstr.repeated_arr);
                    }
                    break;
                }
            }
        }
        free(arr.arr);
    }

    ArgumentParser CreateParser(const char *name, size_t max_arg_len) {
        ArgumentParser parser;
        parser.name = name;
        parser.max_arg_len = max_arg_len;
        InitializeArr(parser.arguments);
        return parser;
    }

    void FreeParser(ArgumentParser& parser) {
        FreeArr(parser.arguments);
    }

    void SetDefaultValue(const AnyArgument& arg) {
        if (arg.arg_type == kFlagArg) {
            *arg._Flag.dest = arg._Flag.default_val;
        }
    }

    void AddFlag(ArgumentParser &parser,
                 const char *short_name,
                 const char *long_name,
                 bool *destination,
                 const char *description,
                 bool default_value) {
        AnyArgument flag_arg{};
        flag_arg.arg_type = kFlagArg;
        flag_arg.short_name = short_name;
        flag_arg.long_name = long_name;
        flag_arg._Flag.dest = destination;
        flag_arg.description = description;
        flag_arg._Flag.default_val = default_value;

        SetDefaultValue(flag_arg);
        AddElementToArr(parser.arguments, flag_arg);
    }

    void AddArgument(ArgumentParser &parser, const char *short_name,
                     const char *long_name, int *destination,
                     const char *description,nargs_required_t is_required,
                     bool (*predicate)(const int& val),
                     const char *predicate_msg) {
        AnyArgument int_arg{};
        int_arg.arg_type = kIntArg;
        int_arg.short_name = short_name;
        int_arg.long_name = long_name;
        int_arg._Int.dest = destination;
        int_arg.description = description;
        int_arg.is_required = is_required;
        int_arg._Int.predicate = predicate;
        int_arg.predicate_msg = predicate_msg;

        AddElementToArr(parser.arguments, int_arg);
    }

    void AddArgument(ArgumentParser &parser, const char *short_name,
                     const char *long_name, float *destination,
                     const char *description, nargs_required_t is_required,
                     bool (*predicate)(const float& val),
                     const char *predicate_msg) {
        AnyArgument float_arg{};
        float_arg.arg_type = kFloatArg;
        float_arg.short_name = short_name;
        float_arg.long_name = long_name;
        float_arg._Float.dest = destination;
        float_arg.description = description;
        float_arg.is_required = is_required;
        float_arg._Float.predicate = predicate;
        float_arg.predicate_msg = predicate_msg;

        AddElementToArr(parser.arguments, float_arg);
    }

    void AddArgument(ArgumentParser &parser, const char *short_name,
                     const char *long_name, void *destination,
                     const char *description, nargs_required_t is_required,
                     bool (*predicate)(const char *const &val),
                     const char *predicate_msg) {
        AnyArgument cstr_arg{};
        cstr_arg.arg_type = kCstrArg;
        cstr_arg.short_name = short_name;
        cstr_arg.long_name = long_name;
        cstr_arg._Cstr.dest = (char*)destination;
        cstr_arg.description = description;
        cstr_arg.is_required = is_required;
        cstr_arg._Cstr.predicate = predicate;
        cstr_arg.predicate_msg = predicate_msg;
        cstr_arg._Cstr.max_size = parser.max_arg_len;

        AddElementToArr(parser.arguments, cstr_arg);
    }

    void AddArgument(ArgumentParser &parser,
                     int *destination,
                     const char *description,
                     nargs_required_t is_required,
                     bool (*predicate)(const int& val),
                     const char *predicate_msg) {
        AddArgument(
            parser, nullptr, nullptr,
            destination, description,
            is_required,
            predicate, predicate_msg
        );
    }

    void AddArgument(ArgumentParser &parser, float *destination,
                     const char *description, nargs_required_t is_required,
                     bool (*predicate)(const float& val),
                     const char *predicate_msg) {
        AddArgument(
            parser, nullptr, nullptr,
            destination, description,
            is_required,
            predicate, predicate_msg
        );
    }

    void AddArgument(ArgumentParser &parser, void *destination,
                     const char *description, nargs_required_t is_required,
                     bool (*predicate)(const char *const &val),
                     const char *predicate_msg) {
        AddArgument(
            parser, nullptr, nullptr,
            destination, description,
            is_required,
            predicate, predicate_msg
        );
    }

    bool ParseFlag(AnyArgument& arg, size_t argc,
                   const char* const* argv, size_t& arg_i) {
        *arg._Flag.dest = true;
        return true;
    }

    bool IsCorrectInt(const char* str) {
        if (str == nullptr || strlen(str) == 0) {
            return true;
        }
        size_t i = 0;
        if (str[0] == '-' || str[0] == '+') {
            ++i;
        }
        for (; i < strlen(str); ++i) {
            if (!(str[i] >= '0' && str[i] <= '9')) {
                return false;
            }
        }
        return true;
    }
    
    bool IsCorrectFloat(const char* str) {
        if (str == nullptr || strlen(str) == 0) {
            return true;
        }
        size_t i = 0;
        if (str[0] == '-' || str[0] == '+') {
            ++i;
        }
        bool found_dot = false;
        for (; i < strlen(str); ++i) {
            if (str[i] == '.') {
                if (found_dot) { return false; }
                found_dot = true;
            } else if (!(str[i] >= '0' && str[i] <= '9')) {
                return false;
            }
        }
        return true;
    }

    inline bool IsArgName(const char* input_name,
                          const AnyArgument& arg,
                          size_t name_len) {
        if (arg.short_name != nullptr &&
            strncmp(arg.short_name, input_name, name_len) == 0) {
            return true;
        }
        if (arg.long_name != nullptr &&
            strncmp(arg.long_name, input_name, name_len) == 0) {
            return true;
        }
        return false;
    }

    inline bool IsAnyArgName(const char* input_name,
                             const ArgumentParser& parser) {
        for (size_t i = 0; i < parser.arguments.args_cnt; ++i) {
            if (IsArgName(input_name, parser.arguments.arr[i], parser.max_arg_len)) {
                return true;
            }
        }
        return false;
    }

    inline bool EqualByDescription(const char* input_descr, const AnyArgument& arg) {
        return arg.description != nullptr &&
               strcmp(arg.description, input_descr) == 0;
    }
    
    bool IsCorrectCstr(const char* str, const AnyArgument& arg) {
        if (str == nullptr) { return false; }
        if (strlen(str) == 0) { return true; }
        size_t i = 0;
        while (i < arg._Cstr.max_size && str[i] != '\0') {
            ++i;
        }
        if (i < arg._Cstr.max_size) {
            return true;
        } else {
            std::cerr << "Too long cstring" << '\n';
            return false;
        }
    }

    inline size_t FindEqualSign(const char* name) {
        size_t i = 0;
        while (name[i] != '\0' && name[i] != '=') {
            ++i;
        }
        return i;
    }

    inline const char* ExtractValue(const AnyArgument& arg, const char* input) {
        if (arg.long_name == nullptr) {
            return input;
        }
        size_t eq = FindEqualSign(input);
        if (input[eq] == '=' && strncmp(input, arg.long_name, eq) == 0) {
            return &input[eq + 1];
        }
        return input;
    }

    bool ParseIntArg(AnyArgument& arg, size_t argc,
                     const char* const* argv, size_t& arg_i) {

        if (IsMultipleArg(arg)) {
            size_t beg = arg_i, end = arg_i;
            while (end < argc && IsCorrectInt(ExtractValue(arg, argv[end]))) {
                ++end;
            }
            size_t shift = arg.repeated_cnt;
            arg.repeated_cnt = shift + end - beg;
            if (shift == 0) {
                arg._Int.repeated_arr = (int*)malloc(arg.repeated_cnt * sizeof(int));
            } else {
                arg._Int.repeated_arr = (int*)realloc(arg._Int.repeated_arr,
                                                      arg.repeated_cnt * sizeof(int));
            }
            if (arg.repeated_cnt == 0) {
                std::cerr << "WARNING: no values found for argument " << arg_i << '\n';
            }
            for (size_t i = shift; i < arg.repeated_cnt; ++i) {
                arg._Int.repeated_arr[i] = atoi(ExtractValue(arg, argv[arg_i++]));
                if (arg._Int.predicate != nullptr
                    && !arg._Int.predicate(arg._Int.repeated_arr[i])) {
                    return false;
                }
            }
            --arg_i;
            *arg._Int.dest = arg._Int.repeated_arr[0];
        } else {
            const char* value = ExtractValue(arg, argv[arg_i]);
            if (!IsCorrectInt(value)) {
                return false;
            }
            *arg._Int.dest = atoi(value);
            if (arg._Int.predicate != nullptr
                && !arg._Int.predicate(*arg._Int.dest)) {
                return false;
            }
        }

        return true;
    }

    bool ParseFloatArg(AnyArgument& arg, size_t argc,
                        const char* const* argv, size_t& arg_i) {
        
        if (IsMultipleArg(arg)) {
            size_t beg = arg_i, end = arg_i;
            while (end < argc && IsCorrectFloat(ExtractValue(arg, argv[end]))) {
                ++end;
            }
            size_t shift = arg.repeated_cnt;
            arg.repeated_cnt = shift + end - beg;
            if (shift == 0) {
                arg._Float.repeated_arr = (float*)malloc(arg.repeated_cnt * sizeof(float));
            } else {
                arg._Float.repeated_arr = (float*)realloc(arg._Float.repeated_arr,
                                                          arg.repeated_cnt * sizeof(float));
            }
            if (arg.repeated_cnt == 0) {
                std::cerr << "WARNING: no values found for argument " << arg_i << '\n';
            }
            for (size_t i = shift; i < arg.repeated_cnt; ++i) {
                arg._Float.repeated_arr[i] = atof(ExtractValue(arg, argv[arg_i++]));
                if (arg._Float.predicate != nullptr
                    && !arg._Float.predicate(arg._Float.repeated_arr[i])) {
                    return false;
                }
            }
            --arg_i;
            *arg._Float.dest = arg._Float.repeated_arr[0];
        } else {
            const char* value = ExtractValue(arg, argv[arg_i]);
            if (!IsCorrectFloat(value)) {
                return false;
            }
            *arg._Float.dest = atof(value);
            if (arg._Float.predicate != nullptr
                && !arg._Float.predicate(*arg._Float.dest)) {
                return false;
            }
        }

        return true;
    }

    bool ParseCstrArg(AnyArgument& arg, size_t argc,
                      const char* const* argv, size_t& arg_i) {
        
        if (IsMultipleArg(arg)) {
            size_t beg = arg_i, end = arg_i;
            while (end < argc && IsCorrectCstr(ExtractValue(arg, argv[end]), arg)) {
                ++end;
            }
            size_t shift = arg.repeated_cnt;
            arg.repeated_cnt = shift + end - beg;
            if (shift == 0) {
                arg._Cstr.repeated_arr = (char**)malloc(
                    arg.repeated_cnt * sizeof(char*)
                );
            } else {
                arg._Cstr.repeated_arr = (char**)realloc(
                    arg._Cstr.repeated_arr,
                    arg.repeated_cnt * sizeof(char*)
                );
            }
            if (arg.repeated_cnt == 0) {
                std::cerr << "WARNING: no values found for argument "
                          << arg_i << '\n';
            }
            for (size_t i = shift; i < arg.repeated_cnt; ++i) {
                char const* value = ExtractValue(arg, argv[arg_i]);
                arg._Cstr.repeated_arr[i] = (char*)malloc(strlen(value) + 1);
                strcpy(arg._Cstr.repeated_arr[i], value);
                ++arg_i;

                if (arg._Cstr.predicate != nullptr){
                    if (!arg._Cstr.predicate(arg._Cstr.repeated_arr[i])) {
                        return false;
                    }
                }
            }
            --arg_i;
            strcpy(arg._Cstr.dest, arg._Cstr.repeated_arr[0]);
        } else {
            const char* value = ExtractValue(arg, argv[arg_i]);
            if (!IsCorrectCstr(value, arg)) {
                return false;
            }
            strcpy(arg._Cstr.dest, value);
            if (arg._Cstr.predicate != nullptr
                && !arg._Cstr.predicate(arg._Cstr.dest)) {
                return false;
            }
        }

        return true;
    }

    bool ParseAnyTypeArg(AnyArgument& arg, size_t argc,
                         const char* const* argv, size_t& arg_i) {
        if (arg.arg_type != kFlagArg && !IsPositionalArg(arg)) {
            if (argv[arg_i][FindEqualSign(argv[arg_i])] != '=') {
                if (arg_i + 1 >= argc) {
                    std::cerr << "No value for argument " << argv[arg_i] << '\n';
                    return false;
                }
                ++arg_i;
            }
        }
        size_t i = arg_i;
        switch (arg.arg_type) {
            case kFlagArg: {
                if (!ParseFlag(arg, argc, argv, i)) {
                    std::cerr << "Invalid value for flag " << arg_i << '\n';
                    return false;
                }
                break;
            }
            case kIntArg: {
                if (!ParseIntArg(arg, argc, argv, i)) {
                    std::cerr << "Invalid value for int " << arg_i << '\n';
                    return false;
                }
                break;
            }
            case kFloatArg: {
                if (!ParseFloatArg(arg, argc, argv, i)) {
                    std::cerr << "Invalid value for float " << arg_i << '\n';
                    return false;
                }
                break;
            }
            case kCstrArg: {
                if (!ParseCstrArg(arg, argc, argv, i)) {
                    std::cerr << "Invalid value for cstring " << arg_i << '\n';
                    return false;
                }
                break;
            }
        }
        arg_i = i;
        return true;
    }

    bool ParseNamedArg(ArgumentParser& parser,
                       size_t argc, size_t& arg_i,
                       const char* const* argv,
                       bool* is_arg_value_set,
                       size_t next_named_arg) {
        size_t i = arg_i;
        bool is_arg_name_found = false;
        for (size_t parser_i = 0; parser_i < parser.arguments.args_cnt; ++parser_i) {
            AnyArgument& arg = parser.arguments.arr[parser_i];
            if (IsArgName(argv[i], arg, FindEqualSign(argv[i]))) {
                is_arg_name_found = true;
                is_arg_value_set[parser_i] = true;
                size_t value_limit = (IsMultipleArg(arg) ? next_named_arg : argc);
                if (!ParseAnyTypeArg(arg, value_limit, argv, i)) {
                    return false;
                }
                break;
            }
        }
        if (is_arg_name_found) {
            arg_i = i;
        }
        return is_arg_name_found;
    }

    bool ParsePositionalArg(ArgumentParser& parser,
                            size_t argc, size_t& arg_i,
                            const char* const* argv,
                            bool* is_arg_value_set) {
        size_t i = arg_i;
        bool is_positional_found = false;
        for (size_t parser_i = 0; parser_i < parser.arguments.args_cnt; ++parser_i) {
            AnyArgument& arg = parser.arguments.arr[parser_i];
            if (!IsPositionalArg(arg)) { continue; }
            if (is_arg_value_set[parser_i]) { continue; }
            
            is_positional_found = true;
            is_arg_value_set[parser_i] = true;
            if (!ParseAnyTypeArg(arg, argc, argv, i)) {
                return false;
            }
            break;
        }
        if (is_positional_found) {
            arg_i = i;
        }
        return is_positional_found;
    }

    bool Parse(ArgumentParser& parser, size_t argc, const char* const* argv){
        bool is_successful = true;
        bool* is_arg_value_set = (bool*)malloc(parser.arguments.args_cnt * sizeof(bool));
        bool* can_be_value = (bool*)malloc(argc * sizeof(bool));

        for (size_t parser_i = 0; parser_i < parser.arguments.args_cnt; ++parser_i) {
            is_arg_value_set[parser_i] = false;
            SetDefaultValue(parser.arguments.arr[parser_i]);
        }
        for (size_t arg_i = 1; arg_i < argc; ++arg_i) {
            can_be_value[arg_i] = !IsAnyArgName(argv[arg_i], parser);
        }
        size_t next_named_arg = 1;

        for (size_t arg_i = 1; arg_i < argc; ++arg_i) {
            if (next_named_arg <= arg_i) { next_named_arg = arg_i + 1; }
            while (next_named_arg < argc && can_be_value[next_named_arg]) {
                ++next_named_arg;
            }
            if (!ParseNamedArg(parser, argc, arg_i,
                               argv, is_arg_value_set, next_named_arg)) {
                if (!ParsePositionalArg(parser, next_named_arg, arg_i,
                                        argv, is_arg_value_set)) {
                    std::cerr << "Unknown argument name: " << argv[arg_i] << '\n';
                    is_successful = false;
                    break;
                }
            }
        }
        
        for (size_t parser_i = 0; parser_i < parser.arguments.args_cnt; ++parser_i) {
            if (IsRequiredArg(parser.arguments.arr[parser_i]) &&
                !is_arg_value_set[parser_i]) {
                std::cerr << "Value for required arg " << parser_i << " not found\n";
                is_successful = false;
            }
        }

        if (parser.print_help) {
            PrintHelp(parser);
            parser.print_help = false;
        }

        free(is_arg_value_set);
        free(can_be_value);
        return is_successful;
    }

    size_t GetRepeatedCount(const ArgumentParser &parser, const char *arg_descr) {
        for (size_t i = 0; i < parser.arguments.args_cnt; ++i) {
            if (EqualByDescription(arg_descr, parser.arguments.arr[i])) {
                return parser.arguments.arr[i].repeated_cnt;
            }
        }
        return 0;
    }

    #define NARGS_GET_REPEATED_CPP(type, field_name)                    \
    bool GetRepeated(const ArgumentParser &parser,                      \
                     const char *arg_descr,                             \
                     size_t index, type* val) {                         \
        for (size_t i = 0; i < parser.arguments.args_cnt; ++i) {        \
            AnyArgument& arg = parser.arguments.arr[i];                 \
            if (EqualByDescription(arg_descr, arg)) {                   \
                if (index >= arg.repeated_cnt) {                        \
                    std::cerr << "WARNING: skip " << i << "th param\n"; \
                    continue;                                           \
                }                                                       \
                *val = arg.field_name.repeated_arr[index];              \
                return true;                                            \
            }                                                           \
        }                                                               \
        return false;                                                   \
    }

    NARGS_GET_REPEATED_CPP(int, _Int)
    NARGS_GET_REPEATED_CPP(float, _Float)
    NARGS_GET_REPEATED_CPP(const char*, _Cstr)

    void AddHelp(ArgumentParser &parser) {
        AddFlag(parser, nullptr, "--help", &parser.print_help, "Prints help");
    }

    void PrintHelp(ArgumentParser &parser) {
        std::cout << "\n\n=== Help Message ===\n";
        for (size_t i = 0; i < parser.arguments.args_cnt; ++i) {
            AnyArgument& arg = parser.arguments.arr[i];
            std::cout << "\nArgument " << (i + 1) << ":\n";
            std::cout << '\t' << arg.description << " (";
            switch (arg.arg_type) {
                case kFlagArg: { std::cout << "Flag"; break; }
                case kIntArg: { std::cout << "Int"; break; }
                case kFloatArg: { std::cout << "Float"; break; }
                case kCstrArg: { std::cout << "Cstr"; break; }
            }
            std::cout << ")\n";
            std::cout << "\t" << (arg.short_name == nullptr ?
                                  "<no-short-name>" : arg.short_name);
            std::cout << "\t" << (arg.long_name == nullptr ?
                                  "<no-long-name>" : arg.long_name);
            std::cout << "\n\t" << (IsPositionalArg(arg) ? "positional" : "named");
            std::cout << ", " << (IsRequiredArg(arg) ? "required" : "optional");
            std::cout << ", " << (IsMultipleArg(arg) ? "multiple" : "single");
            std::cout << '\n';

            if (arg.predicate_msg != nullptr) {
                std::cout << "\tPredicate: " << arg.predicate_msg << '\n';
            }
        }
        std::cout << '\n';
    }

} // namespace nargparse
