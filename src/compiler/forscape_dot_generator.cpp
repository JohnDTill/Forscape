#include "forscape_dot_generator.h"

#include "forscape_linker.h"
#include "forscape_module.h"
#include "forscape_thread_shared_resources.h"
#include "forscape_token.h"

namespace Forscape {

DotGenerator::DotGenerator(const ModuleSharedResources& rsc, std::string& dot_str) noexcept
    : tokens(rsc.module->tokens),
    ast(rsc.parse_tree),
    ts(rsc.ts),
    vs(rsc.vs),
    sym_info{.sym_table = &rsc.symbol_table},
    is_module(true),
    dot_str(dot_str),
    project(rsc.module->project){}

DotGenerator::DotGenerator(const Project& project, const ProgramData& data, const GlobalInfo& info, std::string& dot_str) noexcept
    : ast(data.ast),
    ts(data.ts),
    vs(data.vs),
    sym_info{.global_info = &info},
    is_module(false),
    dot_str(dot_str),
    project(project){}

void DotGenerator::write() {
    dot_str += "digraph {\n    rankdir=TB\n\n";

    std::unordered_map<ParseNode, size_t> parse_node_to_dot_node_map;
    size_t num_nodes = 0;

    buildDot(ast.root);

    for(const Token& token : tokens){
        ParseNode pn = token.pn;
        buildDot(pn);
    }

    dot_str += "}\n";

    // TODO: visualise types
    // TODO: visualise values, including CAS tree values, and simplifications
    // TODO: visualise original tokens
}

void DotGenerator::buildDot(ParseNode pn) {
    if(pn == NONE) return;
    const auto [it, inserted] = parse_node_to_dot_node_map.insert({pn, num_nodes});
    if(!inserted) return;
    num_nodes++;

    std::string id = std::to_string(parse_node_to_dot_node_map[pn]);
    dot_str += "    n" + id + " [label=<";
    writeType(pn);

    TypeIndex type = ast.getInferredType(pn);
    if(type != TypeSystem::UNKNOWN){
        dot_str += "<BR/><FONT POINT-SIZE=\"8\" COLOR=\"purple\">";
        ts.writeType(ast.getInferredType(pn), dot_str);
        dot_str += "</FONT>";
    }

    ParseNode simplification = ast.getSimplification(pn);
    if(simplification != NONE && simplification != pn){
        dot_str += "<BR/><FONT POINT-SIZE=\"8\" COLOR=\"orange\">";
        vs.writeValue(ast.getValueIndex(simplification), dot_str);
        dot_str += "</FONT>";
    }

    dot_str += ">]\n";

    if(ast.getOp(pn) != Code::OP_IDENTIFIER)
    for(size_t i = 0; i < ast.getNumArgs(pn); i++){
        size_t child = ast.arg(pn, i);
        std::string child_id;
        if(child != NONE){
            buildDot(child);
            child_id = std::to_string(parse_node_to_dot_node_map[child]);
        }else{
            child_id = std::to_string(num_nodes++);
            dot_str += "    n" + child_id + " [label=\"NONE\", fillcolor=orange, style=filled]\n";
        }
        dot_str += "    n" + id + "->n" + child_id + "\n";
    }

    // for(const auto& ref : sym_refs){
    //     dot_str += "    n" + std::to_string(ref.first) + "->n" + std::to_string(ref.second)
    //                + "[constraint=false; style=dotted] \n";
    // }
}

void DotGenerator::writeType(ParseNode pn) {
    switch(ast.getOp(pn)){
        case Code::OP_SECONDS: dot_str += "s"; break;
        case Code::OP_MILLISECONDS: dot_str += "ms"; break;
        case Code::OP_MICROSECONDS: dot_str += "μs"; break;
        case Code::OP_NANOSECONDS: dot_str += "ns"; break;
        case Code::OP_PICOSECONDS: dot_str += "ps"; break;
        case Code::OP_MINUTES: dot_str += "min"; break;
        case Code::OP_HOURS: dot_str += "hrs"; break;
        case Code::OP_METERS: dot_str += "m"; break;
        case Code::OP_KILOMETERS: dot_str += "km"; break;
        case Code::OP_CENTIMETERS: dot_str += "cm"; break;
        case Code::OP_MILLIMETERS: dot_str += "mm"; break;
        case Code::OP_MICROMETERS: dot_str += "μm"; break;
        case Code::OP_NANOMETERS: dot_str += "nm"; break;
        case Code::OP_FEET: dot_str += "ft"; break;
        case Code::OP_INCHES: dot_str += "in"; break;
        case Code::OP_MILES: dot_str += "miles"; break;
        case Code::OP_MILES_PER_HOUR: dot_str += "mph"; break;
        case Code::OP_FALSE: dot_str += "false"; break;
        case Code::OP_EQUAL: dot_str += "="; break;
        case Code::OP_NOT_EQUAL: dot_str += "≠"; break;
        case Code::OP_APPROX: dot_str += "≈"; break;
        case Code::OP_NOT_APPROX: dot_str += "≉"; break;
        case Code::OP_NOT_IN: dot_str += "∉"; break;
        case Code::OP_GREATER: dot_str += ">"; break;
        case Code::OP_LESS: dot_str += "<"; break;
        case Code::OP_LOGICAL_AND: dot_str += "∧"; break;
        case Code::OP_LOGICAL_NOT: dot_str += "¬"; break;
        case Code::OP_LOGICAL_OR: dot_str += "∨"; break;
        case Code::OP_TRUE: dot_str += "true"; break;
        case Code::OP_ABS: dot_str += "| |"; break;
        case Code::OP_ACCESSED_VAR: dot_str += ast.str(pn); break;
        case Code::OP_ADDITION: dot_str += "+"; break;
        case Code::OP_BINOMIAL: dot_str += "⁜b"; break;
        case Code::OP_CEIL: dot_str += "⌈ ⌉"; break;
        case Code::OP_CLOSED_SURFACE_INTEGRAL: dot_str += "∯"; break;
        case Code::OP_CLOSED_VOLUME_INTEGRAL: dot_str += "∰"; break;
        case Code::OP_COMMENT: dot_str += "//"; break;
        case Code::OP_CONTOUR_INTEGRAL: dot_str += "∮"; break;
        case Code::OP_CROSS: dot_str += "×"; break;
        case Code::OP_CURL: dot_str += "∇×"; break;
        case Code::OP_CURRENCY_DOLLARS: dot_str += "$"; break;
        case Code::OP_CURRENCY_EUROS: dot_str += "€"; break;
        case Code::OP_CURRENCY_POUNDS: dot_str += "£"; break;
        case Code::OP_DAGGER: dot_str += "†"; break;
        case Code::OP_DECREMENT: dot_str += "x⁻"; break;
        case Code::OP_DERIVATIVE: dot_str += "ⅆy/ⅆx"; break;
        case Code::OP_DIVERGENCE: dot_str += "∇⋅"; break;
        case Code::OP_DIVIDE: dot_str += "÷"; break;
        case Code::OP_DOT: dot_str += "⋅"; break;
        case Code::OP_DOUBLE_INTEGRAL: dot_str += "∬"; break;
        case Code::OP_FACTORIAL: dot_str += "!"; break;
        case Code::OP_FLOOR: dot_str += "⌊ ⌋"; break;
        case Code::OP_FORWARDSLASH: dot_str += "/"; break;
        case Code::OP_FRACTION: dot_str += "⁜f"; break;
        case Code::OP_GRADIENT: dot_str += "∇"; break;
        case Code::OP_IMPLICIT_MULTIPLY: dot_str += "*imp"; break;
        case Code::OP_INCREMENT: dot_str += "x⁺"; break;
        case Code::OP_INFIMUM: dot_str += "inf"; break;
        case Code::OP_INFTY: dot_str += "∞"; break;
        case Code::OP_INNER_PRODUCT: dot_str += "⟨ | ⟩"; break;
        case Code::OP_INTEGRAL: dot_str += "∫"; break;
        case Code::OP_DEFINITE_INTEGRAL: dot_str += "∫"; break;
        case Code::OP_FLOATS: dot_str += "𝔽"; break;
        case Code::OP_LIMIT: dot_str += "lim"; break;
        case Code::OP_MATRIX: dot_str += "⁜⊞"; break;
        case Code::OP_MAX: dot_str += "max"; break;
        case Code::OP_MIN: dot_str += "min"; break;
        case Code::OP_MODULUS: dot_str += "%"; break;
        case Code::OP_MULTIPLICATION: dot_str += "*"; break;
        case Code::OP_NORM: dot_str += "‖ ‖"; break;
        case Code::OP_NORM_INFTY: dot_str += "‖ ‖∞"; break;
        case Code::OP_NORM_1: dot_str += "‖ ‖1"; break;
        case Code::OP_NORM_p: dot_str += "‖ ‖p"; break;
        case Code::OP_INTEGER_LITERAL: dot_str += ast.str(pn); break;
        case Code::OP_DECIMAL_LITERAL: dot_str += ast.str(pn); break;
        case Code::OP_RATIONAL_SCIENTIFIC_LITERAL: dot_str += ast.str(pn); break;
        case Code::OP_INTEGER_SCIENTIFIC_LITERAL: dot_str += ast.str(pn); break;
        case Code::OP_ODOT: dot_str += "⨀"; break;
        case Code::OP_OUTER_PRODUCT: dot_str += "⊗"; break;
        case Code::OP_PARTIAL: dot_str += "∂y/∂x"; break;
        case Code::OP_POWER: dot_str += "^"; break;
        case Code::OP_PRODUCT: dot_str += "∏"; break;
        case Code::OP_ROOT: dot_str += "⁜∛"; break;
        case Code::OP_SQRT: dot_str += "⁜√"; break;
        case Code::OP_SUBSCRIPT_PARTIAL: dot_str += "∂"; break;
        case Code::OP_SUMMATION: dot_str += "Σ"; break;
        case Code::OP_TRANSPOSE: dot_str += "⊤"; break;
        case Code::OP_TRIPLE_INTEGRAL: dot_str += "∭"; break;
        case Code::OP_UINT_PARSED: dot_str += ast.str(pn); break;
        case Code::OP_UNARY_MINUS: dot_str += "-"; break;
        case Code::OP_VEE: dot_str += "∨"; break;
        case Code::OP_WEDGE: dot_str += "∧"; break;
        case Code::OP_SEQUENCE_ENUMERATED: dot_str += "(,,,)"; break;
        case Code::OP_BOOLEANS: dot_str += "𝔹"; break;
        case Code::OP_COMPLEX_NUMS: dot_str += "ℂ "; break;
        case Code::OP_COMPLEX_WRAPPER: dot_str += "ℂ<>"; break;
        case Code::OP_INTEGERS: dot_str += "ℤ"; break;
        case Code::OP_INTERSECTION: dot_str += "∩"; break;
        case Code::OP_INTERVAL_CLOSE_CLOSE: dot_str += "[,]"; break;
        case Code::OP_INTERVAL_CLOSE_OPEN: dot_str += "[,)"; break;
        case Code::OP_INTERVAL_INTEGER: dot_str += "⟦,⟧"; break;
        case Code::OP_INTERVAL_OPEN_CLOSE: dot_str += "(,]"; break;
        case Code::OP_INTERVAL_OPEN_OPEN: dot_str += "(,)"; break;
        case Code::OP_NARY_INTERSECTION: dot_str += "⁜⋂"; break;
        case Code::OP_NARY_UNION: dot_str += "⁜⋃"; break;
        case Code::OP_NARY_UNIONPLUS: dot_str += "⁜⨄"; break;
        case Code::OP_NATURALS: dot_str += "ℕ"; break;
        case Code::OP_NEGATIVE_RATIONALS: dot_str += "ℚ⁻"; break;
        case Code::OP_NEGATIVE_REALS: dot_str += "ℝ⁻"; break;
        case Code::OP_POSITIVE_RATIONALS: dot_str += "ℚ⁺"; break;
        case Code::OP_POSITIVE_REALS: dot_str += "ℝ⁺"; break;
        case Code::OP_QUATERNIONS: dot_str += "ℍ"; break;
        case Code::OP_RATIONALS: dot_str += "ℚ"; break;
        case Code::OP_REALS: dot_str += "ℝ"; break;
        case Code::OP_PRIMES: dot_str += "ℙ"; break;
        case Code::OP_SPECIAL_ORTHOGONAL: dot_str += "SO"; break;
        case Code::OP_SET_BUILDER: dot_str += "{ | }"; break;
        case Code::OP_SET_ENUMERATED: dot_str += "{,,,}"; break;
        case Code::OP_UNION: dot_str += "∪"; break;
        case Code::OP_STRING:
            dot_str += "<FONT COLOR=\"green\">\"";
            dot_str += ast.str(pn).substr(1, ast.str(pn).size()-2);
            dot_str += "\"</FONT>";
            break;
        case Code::OP_ALEPH: dot_str += "ℵ"; break;
        case Code::OP_BACKSLASH: dot_str += "\\\\"; break;
        case Code::OP_BETH: dot_str += "ℶ"; break;
        case Code::OP_CALL: dot_str += "f( )"; break;
        case Code::OP_CARDINALITY: dot_str += "#"; break;
        case Code::OP_CASES: dot_str += "⁜c"; break;
        case Code::OP_CONDITIONAL_PROBABLITY: dot_str += "P( | )"; break;
        case Code::OP_EMPTY_SET: dot_str += "∅"; break;
        case Code::OP_ERROR: dot_str += "err"; break;
        case Code::OP_EVAL: dot_str += "⁜_|"; break;
        case Code::OP_FUN_SIGNATURE: dot_str += "f:×→"; break;
        case Code::OP_GROUP_BRACKET: dot_str += "[ ]"; break;
        case Code::OP_GROUP_PAREN: dot_str += "( )"; break;
        case Code::OP_IDENTIFIER:{
            if(is_module){
                if(ast.getSym(pn) == nullptr){
                    dot_str += ast.str(pn);
                    dot_str += "<BR/><FONT POINT-SIZE=\"8\" COLOR=\"red\">LOOKUP FAIL</FONT>";
                }else{
                    dot_str += ast.str(pn);
                }
            }else{
                size_t symbol_index = ast.getGlobalSymbolIndex(pn);
                if(symbol_index == NONE){
                    dot_str += ast.str(pn);
                    dot_str += "<BR/><FONT POINT-SIZE=\"8\" COLOR=\"red\">LOOKUP FAIL</FONT>";
                }else{
                    const size_t module_index = sym_info.global_info->getModuleIndex(symbol_index);
                    const Module& module = *project.getModule(module_index);
                    const size_t local_index = symbol_index - sym_info.global_info->module_symbol_offset[module_index];
                    std::cout << "Symbol global index: " << symbol_index
                              << ", local index: " << local_index
                              << ", module index: " << module_index << std::endl;
                    const Symbol* sym = module.symbols()[local_index];
                    if(sym->declaration_closure_depth == 0){
                        // Prefix global vars
                        dot_str += pathToUtf8(module.path().stem());
                        dot_str += '.';
                    }
                    dot_str += ast.str(pn);
                }
            }
            break;
        }
        case Code::OP_IN: dot_str += "∈"; break;
        case Code::OP_MINUS_PLUS_BINARY: dot_str += "∓"; break;
        case Code::OP_MINUS_PLUS_UNARY: dot_str += "∓"; break;
        case Code::OP_PLUS_MINUS_BINARY: dot_str += "±"; break;
        case Code::OP_PLUS_MINUS_UNARY: dot_str += "±"; break;
        case Code::OP_PROPORTIONAL: dot_str += "∝"; break;
        case Code::OP_SET_LITERAL_DIMENSIONS: dot_str += "dim"; break;
        case Code::OP_SUBSCRIPT_ACCESS: dot_str += "xᵢ"; break;
        case Code::OP_SUBTRACTION: dot_str += "-"; break;
        case Code::OP_SUPREMUM: dot_str += "sup"; break;
        case Code::OP_TICK_DERIVATIVE: dot_str += "'"; break;
        case Code::OP_LAMBDA: dot_str += "λ-fun"; break;
        case Code::OP_LIST: dot_str += "list"; break;
        case Code::OP_READ_GLOBAL: dot_str += ast.str(pn); break;
        case Code::OP_READ_UPVALUE: dot_str += ast.str(pn); break;
        case Code::OP_SINE: dot_str += "sin"; break;
        case Code::OP_COSINE: dot_str += "cos"; break;
        case Code::OP_TANGENT: dot_str += "tan"; break;
        case Code::OP_ARCSINE: dot_str += "arcsin"; break;
        case Code::OP_ARCCOSINE: dot_str += "arccos"; break;
        case Code::OP_ARCTANGENT: dot_str += "arctan"; break;
        case Code::OP_ARCTANGENT2: dot_str += "arctan2"; break;
        case Code::OP_COSECANT: dot_str += "csc"; break;
        case Code::OP_SECANT: dot_str += "sec"; break;
        case Code::OP_COTANGENT: dot_str += "cot"; break;
        case Code::OP_ARCCOSECANT: dot_str += "arccsc"; break;
        case Code::OP_ARCSECANT: dot_str += "arcsec"; break;
        case Code::OP_ARCCOTANGENT: dot_str += "arccot"; break;
        case Code::OP_HYPERBOLIC_SINE: dot_str += "sinh"; break;
        case Code::OP_HYPERBOLIC_COSINE: dot_str += "cosh"; break;
        case Code::OP_HYPERBOLIC_TANGENT: dot_str += "tanh"; break;
        case Code::OP_HYPERBOLIC_ARCSINE: dot_str += "asinh"; break;
        case Code::OP_HYPERBOLIC_ARCCOSINE: dot_str += "acosh"; break;
        case Code::OP_HYPERBOLIC_ARCTANGENT: dot_str += "atanh"; break;
        case Code::OP_HYPERBOLIC_COSECANT: dot_str += "csch"; break;
        case Code::OP_HYPERBOLIC_SECANT: dot_str += "sech"; break;
        case Code::OP_HYPERBOLIC_COTANGENT: dot_str += "coth"; break;
        case Code::OP_HYPERBOLIC_ARCCOSECANT: dot_str += "acsch"; break;
        case Code::OP_HYPERBOLIC_ARCSECANT: dot_str += "asech"; break;
        case Code::OP_HYPERBOLIC_ARCCOTANGENT: dot_str += "acoth"; break;
        case Code::OP_EXP: dot_str += "exp"; break;
        case Code::OP_NATURAL_LOG: dot_str += "ln"; break;
        case Code::OP_LOGARITHM: dot_str += "log"; break;
        case Code::OP_LOGARITHM_BASE: dot_str += "log"; break;
        case Code::OP_ALGORITHM: dot_str += "alg"; break;
        case Code::OP_ASSIGN: dot_str += "←"; break;
        case Code::OP_REASSIGN: dot_str += "←"; break;
        case Code::OP_BLOCK: if(pn == ast.root) dot_str += "root"; else dot_str += "block"; break;
        case Code::OP_DEFINE_EQUALS: dot_str += "≔"; break;
        case Code::OP_EXPR_STMT: dot_str += "expr\\nstmt"; break;
        case Code::OP_FUN_DEF: dot_str += "f:()↦"; break;
        case Code::OP_IF: dot_str += "if"; break;
        case Code::OP_IF_ELSE: dot_str += "if/else"; break;
        case Code::OP_PRINT: dot_str += "print"; break;
        case Code::OP_RETURN: dot_str += "return"; break;
        case Code::OP_RETURN_EMPTY: dot_str += "return"; break;
        case Code::OP_WHILE: dot_str += "while"; break;
        case Code::OP_ZERO_MATRIX: dot_str += "0_mat"; break;
        case Code::OP_ONES_MATRIX: dot_str += "1_mat"; break;
        case Code::OP_IDENTITY_MATRIX: dot_str += "I_mat"; break;
        case Code::OP_IDENTITY_AUTOSIZE: dot_str += "I_auto"; break;
        case Code::OP_UNIT_VECTOR: dot_str += "e_vec"; break;
        case Code::OP_UNIT_VECTOR_AUTOSIZE: dot_str += "e_vec"; break;
        case Code::OP_LENGTH: dot_str += "len"; break;
        case Code::OP_BREAK: dot_str += "break"; break;
        case Code::OP_CONTINUE: dot_str += "continue"; break;
        case Code::OP_FOR: dot_str += "for"; break;
        case Code::OP_RANGED_FOR: dot_str += "for each"; break;
        case Code::OP_NAUGHT: dot_str += "*"; break;
        case Code::OP_PSEUDO_INVERSE: dot_str += "+"; break;
        case Code::OP_ASSERT: dot_str += "assert"; break;
        case Code::OP_ERROR_FUNCTION: dot_str += "erf"; break;
        case Code::OP_COMP_ERR_FUNC: dot_str += "erfc"; break;
        case Code::OP_PI: dot_str += ast.str(pn); break;
        case Code::OP_EULERS_NUMBER: dot_str += ast.str(pn); break;
        case Code::OP_GOLDEN_RATIO: dot_str += ast.str(pn); break;
        case Code::OP_SPEED_OF_LIGHT: dot_str += ast.str(pn); break;
        case Code::OP_PLANCK_CONSTANT: dot_str += ast.str(pn); break;
        case Code::OP_REDUCED_PLANCK_CONSTANT: dot_str += ast.str(pn); break;
        case Code::OP_STEFAN_BOLTZMANN_CONSTANT: dot_str += ast.str(pn); break;
        case Code::OP_GRAVITY: dot_str += "g"; break;
        case Code::OP_ACCENT_HAT: dot_str += ast.str(pn); break;
        case Code::OP_ELEMENTWISE_ASSIGNMENT: dot_str += "←"; break;
        case Code::OP_SLICE_STEPPED: dot_str += "a:b:c"; break;
        case Code::OP_SLICE: dot_str += "a:b"; break;
        case Code::OP_SLICE_ALL: dot_str += ":"; break;
        case Code::OP_SINGLE_CHAR_MULT_PROXY: dot_str += "⟳"; break;
        case Code::OP_BIJECTIVE_MAPPING: dot_str += "^∨"; break;
        case Code::OP_LINEAR_SOLVE: dot_str += "A⁻¹b"; break;
        case Code::OP_INVERT: dot_str += "⁻¹"; break;
        case Code::OP_NORM_SQUARED: dot_str += "‖x‖²"; break;
        case Code::OP_DO_NOTHING: dot_str += "-DN-"; break;
        case Code::OP_REASSIGN_SUBSCRIPT: dot_str += "xₙ ← y"; break;
        case Code::OP_MATRIX_LITERAL: dot_str += ast.str(pn); break;
        case Code::OP_IDENTITY_OF_SIZE: dot_str += ast.str(pn); break;
        case Code::OP_ZERO_OF_SIZE: dot_str += ast.str(pn); break;
        case Code::OP_PLOT: dot_str += ast.str(pn); break;
        case Code::OP_ROWS: dot_str += ast.str(pn); break;
        case Code::OP_COLS: dot_str += ast.str(pn); break;
        case Code::OP_AMBIGUOUS_PARENTHETICAL: dot_str += "f(x)?"; break;
        case Code::OP_IMAGINARY: dot_str += "i"; break;
        case Code::OP_SIGN_FUNCTION: dot_str += "sgn"; break;
        case Code::OP_SUBSET: dot_str += "⊂"; break;
        case Code::OP_SUBSET_EQ: dot_str += "⊆"; break;
        case Code::OP_NOT_MEMBER: dot_str += "∉"; break;
        case Code::OP_ACCENT_BAR: dot_str += "x̅"; break;
        case Code::OP_COMPLEMENT: dot_str += "∁"; break;
        case Code::OP_MAYBE_TRANSPOSE: dot_str += "Aᵀ"; break;
        case Code::OP_UNDEFINED: dot_str += "undefined"; break;
        case Code::OP_GAMMA_FUNCTION: dot_str += "Γ(…)"; break;
        case Code::OP_COMPOSITION: dot_str += "f ∘ g"; break;
        case Code::OP_UNKNOWN_LIST: dot_str += "unk"; break;
        case Code::OP_IMPORT: dot_str += "import"; break;
        case Code::OP_FROM_IMPORT: dot_str += "import_from"; break;
        case Code::OP_FILE_REF:{
            dot_str += ast.str(pn);
            dot_str += "<FONT POINT-SIZE=\"5\" COLOR=\"green\"><BR/><BR/>";
            const size_t module_id = ast.getModuleId(pn);
            if(module_id != NONE){
                dot_str += pathToUtf8(project.getModule(module_id)->path());
            }else{
                dot_str += "File not found";
            }
            dot_str += "</FONT>";
            break;
        }
        case Code::OP_SCOPE_ACCESS: dot_str += "a.b"; break;
        case Code::OP_CLASS: dot_str += "class"; break;
        case Code::OP_CASE: dot_str += "case"; break;
        case Code::OP_DEFAULT: dot_str += "default"; break;
        case Code::OP_SWITCH: dot_str += "switch"; break;
        case Code::OP_SWITCH_NUMERIC: dot_str += "switch"; break;
        case Code::OP_SWITCH_STRING: dot_str += "switch"; break;
        case Code::OP_ENUM: dot_str += "enum"; break;
        case Code::OP_LEXICAL_SCOPE: dot_str += "lex"; break;
        case Code::OP_SETTINGS_UPDATE: dot_str += "🛠"; break;
        case Code::OP_PRIVATE: dot_str += "private"; break;
        case Code::OP_PUBLIC: dot_str += "public"; break;
        case Code::OP_MAYBE_MEMBER: dot_str += ast.str(pn); break;
        case Code::OP_SYM: dot_str += ast.str(pn); break;
        case Code::OP_LET: dot_str += ast.str(pn); break;
        case Code::OP_SYMBOLIC_VAR: dot_str += ast.str(pn); break;
        case Code::OP_KEYWORD_ARG: dot_str += ast.str(pn); break;
        case Code::OP_VALUE:
            dot_str += "<FONT COLOR=\"orange\">";
            vs.writeValue(ast.getValueIndex(pn), dot_str);
            dot_str += "</FONT>";
            break;
    }
}

}  // namespace Forscape
