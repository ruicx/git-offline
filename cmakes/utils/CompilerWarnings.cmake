# =============================================================================
# CompilerWarnings.cmake
#
# Apply compiler diagnostics only to project targets
# Usage: target_link_libraries(my_target PRIVATE offline_compiler_warnings)
# =============================================================================

include_guard(GLOBAL)

add_library(offline_compiler_warnings INTERFACE)
if(MSVC)
  target_compile_options(
    offline_compiler_warnings
    INTERFACE
      # Enable high-level diagnostics
      /W4
      # Require standard C++ semantics
      /permissive-
      # Diagnose conversions that may lose data
      /w14242
      # Detect lossy conversions in bit-field assignments
      /w14254
      # Check polymorphic classes for non-virtual destructors
      /w14265
      # Catch unsigned comparisons with negative constants
      /w14287
      # Diagnose use of a loop variable outside its scope
      /w14289
      # Detect comparisons with constant results
      /w14296
      # Catch pointer truncation
      /w14311
      # Flag use of this in member initializer lists
      /w14355
      # Detect shadowed locals
      /w14456
      # Detect shadowed parameters
      /w14457
      # Detect shadowed members
      /w14458
      # Detect shadowed globals
      /w14459
      # Report unreferenced inline functions removed by the compiler
      /w14514
      # Check discarded expressions before commas
      /w14548
      # Detect unused expression results
      /w14555
      # Catch unknown warning numbers in pragmas
      /w14619
      # Diagnose unsafe initialization of local statics
      /w14640
      # Detect unexpected sign extension
      /w14826
      # Catch wide literals cast to narrow pointers
      /w14905
      # Catch narrow literals cast to wide pointers
      /w14906
      # Diagnose multiple implicit user-defined conversions
      /w14928
      # Flag reinterpret_cast between related classes
      /w14946
  )
  # SDL checks promote selected diagnostics to errors independently of /WX
  if(GIT_OFFLINE_WARNINGS_AS_ERRORS)
    target_compile_options(offline_compiler_warnings INTERFACE /sdl /WX)
  endif()
elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
  target_compile_options(
    offline_compiler_warnings
    INTERFACE
      # Enable common diagnostics
      -Wall
      # Include additional control flow and usage checks
      -Wextra
      # Diagnose nonstandard extensions
      -Wpedantic
      # Detect value-changing implicit conversions
      -Wconversion
      # Check signed and unsigned conversions
      -Wsign-conversion
      # Detect unintended promotion from float to double
      -Wdouble-promotion
      # Report hidden names
      -Wshadow
      # Flag C-style casts
      -Wold-style-cast
      # Detect casts that discard qualifiers
      -Wcast-qual
      # Check casts that increase alignment requirements
      -Wcast-align
      # Check polymorphic destructors
      -Wnon-virtual-dtor
      # Catch hidden virtual overloads
      -Woverloaded-virtual
      # Diagnose missing return values
      -Wreturn-type
      # Require intentional switch fallthrough
      -Wimplicit-fallthrough
      # Check enum cases even with a default label
      -Wswitch-enum
      # Validate format strings and arguments
      -Wformat=2
      # Detect reads before initialization
      -Wuninitialized
      # Flag undefined identifiers in preprocessor conditions
      -Wundef
      # Detect provable null pointer accesses
      -Wnull-dereference
      # Detect repeated declarations
      -Wredundant-decls
      # Reject variable-length array extensions in strict builds
      -Wvla
      # Diagnose dynamic stack allocation
      -Walloca
      # Prefer nullptr over integer zero
      -Wzero-as-null-pointer-constant
  )
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(
      offline_compiler_warnings
      INTERFACE
        # Diagnose narrowing in list initialization
        -Wnarrowing
        # Highlight missing override specifiers
        -Wsuggest-override
        # Check externally visible functions for prior declarations
        -Wmissing-declarations
        # Detect possible output buffer overflows
        -Wformat-overflow=2
        # Detect possible formatted output truncation
        -Wformat-truncation=2
        # Check conditionally initialized values
        -Wmaybe-uninitialized
        # Flag calls to deprecated APIs
        -Wdeprecated-declarations
        # Detect suspicious logical operators
        -Wlogical-op
        # Catch indentation that obscures control flow
        -Wmisleading-indentation
    )
  else()
    target_compile_options(
      offline_compiler_warnings
      INTERFACE
        # Check consistent use of override
        -Winconsistent-missing-override
        # Flag obsolete register declarations
        -Wregister
        # Detect unused entities
        -Wunused
        # Check range loops for unnecessary copies
        -Wrange-loop-analysis
        # Diagnose redundant or ineffective moves
        -Wmove
        # Flag deprecated language features
        -Wdeprecated
        # Check unnecessary packing attributes
        -Wpacked
        # Detect redundant semicolons
        -Wextra-semi
        # Check unreachable statements
        -Wunreachable-code
    )
  endif()
  if(GIT_OFFLINE_WARNINGS_AS_ERRORS)
    target_compile_options(offline_compiler_warnings INTERFACE -Werror)
  endif()
elseif(GIT_OFFLINE_WARNINGS_AS_ERRORS)
  message(
    FATAL_ERROR
    "[git-offline] Strict warnings are unavailable for ${CMAKE_CXX_COMPILER_ID}"
  )
endif()
