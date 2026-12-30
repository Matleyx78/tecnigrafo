#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Tecnigrafo authors
#
# Pass merged stdout/stderr (or the log file given as the only argument)
# through unchanged, then emit at most ten GitHub error annotations, so that
# an agent without access to the CI logs can still read why a step failed.
# Use with pipefail so a failing producer still fails CI.
#
# Recognised: GCC/Clang/clang-format diagnostics, MSVC diagnostics, CMake
# errors, linker errors, GoogleTest failures, sanitizer reports and failed
# verification cases (only the first difference of each). A ctest failure that
# produced none of these (a crash, a timeout) is reported by test name; a test
# that ctest reports as skipped is not a failure and is never reported.
#
# For a step that is not a build or a test (a Python script, say), run the
# script in the tail mode only after the step failed:
#
#     ci-annota.sh --coda TITLE [log file]
#
# It prints one error annotation holding the last lines of the log. Before it,
# for the ezdxf oracle (tests/verifica/oracolo/controlla_casi.py), one error
# annotation per failing question, on its line of domande.tgq, with the
# expected and the ezdxf answers: in the log they come before the final
# summary, so the tail alone cuts them off (docs/DECISIONI.md, 2026-11-28).
#
# A case that tecnigrafo-script finds invalid ("INVALID: <case>: <message>")
# gets its own annotation, on the line the message names when it names one.
#
# Written for bash 3.2, the one of macOS, which the CI no longer runs
# (docs/adr/0065): hence no associative arrays, and no quotes in the
# replacement part of ${var//pattern/replacement}.
set -euo pipefail

usage() {
    echo "usage: ci-annota.sh [log file]" >&2
    echo "       ci-annota.sh --coda TITLE [log file]" >&2
    exit 2
}

tail_title=
if (( $# >= 1 )) && [[ $1 == --coda ]]; then
    (( $# >= 2 && $# <= 3 )) || usage
    tail_title=$2
    shift 2
fi
if (( $# > 1 )); then
    usage
fi
if (( $# == 1 )); then
    exec < "$1"
fi

count=0
annotations=()
ctest_failures=()
case_name=
case_message=
case_line=
expected=
gtest_file=
gtest_line=
gtest_message=
gtest_lines=0
cmake_file=
cmake_line=
cmake_message=
cmake_lines=0
workspace=${GITHUB_WORKSPACE:-$PWD}
workspace=${workspace//\\//}
nl=$'\n'

escape_data() {
    REPLY=${1//'%'/%25}
    REPLY=${REPLY//$'\r'/%0D}
    REPLY=${REPLY//$'\n'/%0A}
}

escape_property() {
    escape_data "$1"
    REPLY=${REPLY//':'/%3A}
    REPLY=${REPLY//','/%2C}
}

# Prints one error annotation, with file and line when there is a file.
emit() {
    local file=$1 line=$2 title=$3 properties=
    file=${file//\\//}
    file=${file#"$workspace/"}
    if [[ -n $file ]]; then
        escape_property "$file"
        properties="file=$REPLY,line=$line,"
    fi
    escape_property "$title"
    properties+="title=$REPLY"
    escape_data "$4"
    printf '::error %s::%s\n' "$properties" "$REPLY"
}

if [[ -n $tail_title ]]; then
    log=$(cat)
    # Failing questions of the ezdxf oracle: "<file>.tgq:<line>: <question>"
    # followed by "  expected: ..." and "  ezdxf: ...".
    oracle_question='^(.+\.tgq):([0-9]+): (.*)$'
    oracle_expected='^[[:space:]]+expected: (.*)$'
    oracle_answer='^[[:space:]]+(ezdxf|actual): +(.*)$'
    oracle_count=0
    q_file=
    q_line=
    q_text=
    q_expected=
    while IFS= read -r line || [[ -n $line ]]; do
        line=${line%$'\r'}
        if [[ $line =~ $oracle_question ]]; then
            q_file=${BASH_REMATCH[1]}
            q_line=${BASH_REMATCH[2]}
            q_text=${BASH_REMATCH[3]}
            q_expected=
            case $q_text in
                skipped*|'audit '*) q_file= ;;
            esac
        elif [[ -n $q_file && $line =~ $oracle_expected ]]; then
            q_expected=${BASH_REMATCH[1]}
        elif [[ -n $q_file && -n $q_expected && $line =~ $oracle_answer ]]; then
            oracle_count=$((oracle_count + 1))
            if (( oracle_count <= 9 )); then
                emit "$q_file" "$q_line" "$tail_title" \
                    "$q_text | expected: $q_expected | ${BASH_REMATCH[1]}: ${BASH_REMATCH[2]}"
            fi
            q_file=
        fi
    done <<< "$log"
    if (( oracle_count > 9 )); then
        printf '::error title=Additional diagnostics::%s more failing questions omitted; see the full log.\n' "$((oracle_count - 9))"
    fi
    # The last lines of the log, each cut to 300 characters, as one annotation.
    tail_text=$(printf '%s\n' "$log" | tail -n 15 | cut -c1-300)
    escape_property "$tail_title"
    tail_property=$REPLY
    escape_data "$tail_text"
    printf '::error title=%s::%s\n' "$tail_property" "$REPLY"
    exit 0
fi

annotate() {
    count=$((count + 1))
    if (( count <= 9 )); then
        local file=$1 line=$2 title=$3 message=$4 properties=
        # MSVC prints Windows paths; annotations want repository-relative ones.
        file=${file//\\//}
        file=${file#"$workspace/"}
        if [[ -n $file ]]; then
            escape_property "$file"
            properties=" file=$REPLY,line=$line"
            if [[ -n $5 ]]; then
                properties+=",col=$5"
            fi
        fi
        if [[ -n $title ]]; then
            escape_property "$title"
            properties+="${properties:+,}title=$REPLY"
            [[ $properties == ' '* ]] || properties=" $properties"
        fi
        escape_data "$message"
        annotations+=("::error$properties::$REPLY")
    fi
}

finish_case() {
    if [[ -n $case_name ]]; then
        # Image failures and execution errors have no report line to attach to.
        annotate "" "" "$case_name" "$case_message" ""
    fi
    case_name=
    case_line=
    expected=
}

finish_gtest() {
    if [[ -n $gtest_file ]]; then
        annotate "$gtest_file" "$gtest_line" "GoogleTest" "$gtest_message" ""
    fi
    gtest_file=
    gtest_line=
    gtest_message=
    gtest_lines=0
}

finish_cmake() {
    if [[ -n $cmake_file ]]; then
        annotate "$cmake_file" "$cmake_line" "CMake" "$cmake_message" ""
    fi
    cmake_file=
    cmake_line=
    cmake_message=
    cmake_lines=0
}

diagnostic='^(.+):([0-9]+):([0-9]+): (warning|error|fatal error|runtime error): (.*)$'
msvc_diagnostic='^(.+)\(([0-9]+)(,([0-9]+))?\) ?: (warning|error|fatal error) ([A-Z]+[0-9]+: .*)$'
linker='(undefined reference to|error LNK[0-9]+:|Undefined symbols for architecture|ld: error:)'
sanitizer='^[[:space:]]*SUMMARY: ([A-Za-z]+Sanitizer): (.*)$'
gtest_failure='^(.+):([0-9]+): Failure$'
gtest_msvc_failure='^(.+)\(([0-9]+)\): error: (.*)$'
cmake_error_at='^CMake Error at (.+):([0-9]+) \(.+\):$'
cmake_error='^CMake Error: (.*)$'
ctest_failed='Test +#[0-9]+: ([^ ]+) [ .]*\*\*\*(.*[^ ])[[:space:]]+[0-9.]+ sec'
failed='^[[:space:]]*FAILED: (.+: .+)$'
report_line='^[[:space:]]+line ([0-9]+)$'
expected_line='^[[:space:]]+expected: (.*)$'
obtained_line='^[[:space:]]+obtained: (.*)$'
invalid='^INVALID: ([^ ]+): (.+)$'
invalid_at='^([^ ,:]+), line ([0-9]+): (.*)$'

while IFS= read -r line || [[ -n $line ]]; do
    printf '%s\n' "$line"
    # CTest output can carry CRs even on Linux; PowerShell logs always do.
    parsed=${line%$'\r'}

    # A GoogleTest failure message runs until a blank line or a "[" line.
    if [[ -n $gtest_file ]]; then
        if [[ -z $parsed || $parsed == '['* || $parsed =~ $gtest_failure \
              || $parsed =~ $gtest_msvc_failure ]] || (( gtest_lines >= 8 )); then
            finish_gtest
        else
            gtest_message+="${gtest_message:+$nl}$parsed"
            gtest_lines=$((gtest_lines + 1))
            continue
        fi
    fi

    # A CMake error message is the indented block under its "CMake Error at" line.
    if [[ -n $cmake_file ]]; then
        if [[ $parsed == ' '* ]] && (( cmake_lines < 6 )); then
            text=${parsed#"${parsed%%[![:space:]]*}"}
            cmake_message+="${cmake_message:+$nl}$text"
            cmake_lines=$((cmake_lines + 1))
            continue
        elif [[ -z $parsed && -z $cmake_message ]]; then
            continue
        else
            finish_cmake
        fi
    fi

    if [[ $parsed =~ $diagnostic ]]; then
        annotate "${BASH_REMATCH[1]}" "${BASH_REMATCH[2]}" "" \
            "${BASH_REMATCH[4]}: ${BASH_REMATCH[5]}" "${BASH_REMATCH[3]}"
    elif [[ $parsed =~ $msvc_diagnostic ]]; then
        annotate "${BASH_REMATCH[1]}" "${BASH_REMATCH[2]}" "" \
            "${BASH_REMATCH[5]} ${BASH_REMATCH[6]}" "${BASH_REMATCH[4]}"
    elif [[ $parsed =~ $cmake_error_at ]]; then
        cmake_file=${BASH_REMATCH[1]}
        cmake_line=${BASH_REMATCH[2]}
    elif [[ $parsed =~ $cmake_error ]]; then
        annotate "" "" "CMake" "${BASH_REMATCH[1]}" ""
    elif [[ $parsed =~ $gtest_failure ]]; then
        gtest_file=${BASH_REMATCH[1]}
        gtest_line=${BASH_REMATCH[2]}
    elif [[ $parsed =~ $gtest_msvc_failure ]]; then
        gtest_file=${BASH_REMATCH[1]}
        gtest_line=${BASH_REMATCH[2]}
        gtest_message=${BASH_REMATCH[3]}
    elif [[ $parsed =~ $sanitizer ]]; then
        annotate "" "" "${BASH_REMATCH[1]}" "${BASH_REMATCH[2]}" ""
    elif [[ $parsed =~ $linker ]]; then
        annotate "" "" "Linker" "$parsed" ""
    elif [[ $parsed =~ $ctest_failed ]]; then
        # "***Skipped" is a test that opted out (exit code 77), not a failure.
        ctest_name=${BASH_REMATCH[1]}
        ctest_result=${BASH_REMATCH[2]}
        if [[ $ctest_result != Skipped* ]]; then
            ctest_failures+=("$ctest_name: $ctest_result")
        fi
    elif [[ $parsed =~ $failed ]]; then
        finish_case
        case_message=${BASH_REMATCH[1]}
        case_name=${case_message%%: *}
    elif [[ $parsed =~ $invalid ]]; then
        finish_case
        invalid_case=${BASH_REMATCH[1]#"$workspace/"}
        invalid_message=${BASH_REMATCH[2]}
        if [[ $invalid_message =~ $invalid_at ]]; then
            annotate "$invalid_case/${BASH_REMATCH[1]}" "${BASH_REMATCH[2]}" \
                "INVALID $invalid_case" "${BASH_REMATCH[3]}" ""
        else
            annotate "" "" "INVALID $invalid_case" "$invalid_message" ""
        fi
    elif [[ $parsed == pending:* || $parsed == passed:* ]]; then
        finish_case
    elif [[ -n $case_name && $parsed =~ $report_line ]]; then
        case_line=${BASH_REMATCH[1]}
    elif [[ -n $case_line && $parsed =~ $expected_line ]]; then
        expected=${BASH_REMATCH[1]}
    elif [[ -n $case_line && $parsed =~ $obtained_line ]]; then
        obtained=${BASH_REMATCH[1]}
        # Both verification levels compare this repository-relative report.
        case_path=${case_name% (level 2)}
        case_path=${case_path#"$workspace/"}
        annotate "$case_path/atteso.txt" "$case_line" "$case_name" \
            "line $case_line: expected: $expected; obtained: $obtained" ""
        case_name=
        case_line=
    fi
done
finish_gtest
finish_cmake
finish_case

# Name the failed tests only when nothing more precise explains them.
if (( count == 0 && ${#ctest_failures[@]} > 0 )); then
    for failure in "${ctest_failures[@]}"; do
        annotate "" "" "ctest" "$failure (no diagnostic recognised; see the log)" ""
    done
fi

if (( ${#annotations[@]} > 0 )); then
    printf '%s\n' "${annotations[@]}"
fi
if (( count > 9 )); then
    printf '::error title=Additional diagnostics::%s more errors omitted; see the full log.\n' "$((count - 9))"
fi
