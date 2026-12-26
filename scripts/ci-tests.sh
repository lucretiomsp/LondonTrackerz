#!/usr/bin/env bash
# Headless tests of a built Soft Computing Tracker: the app's own offline self-tests (Source/SelfTests.h)
# plus render sanity checks. Works the same on macOS, Linux and Windows (Git Bash).
#
#   scripts/ci-tests.sh <path-to-app-executable> [output-dir]
#
# Every test runs even if an earlier one failed; the exit code is 1 if any gating test failed.
# LT_TEST_OPTIONAL="name name ..." lists tests whose failure is only reported (not gating).
# LT_TEST_CMAJOR=1 adds the Cmajor tests (for a build with Cmajor support and its engine bundled).
set -u

APP="${1:?usage: ci-tests.sh <app executable> [output dir]}"
OUT="${2:-test-output}"
OPTIONAL=" ${LT_TEST_OPTIONAL:-} "
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"

PASSED=()
FAILED=()
WARNED=()

# run <name> <expected output file or ""> <app args...>
run() {
    local name="$1" expect="$2"
    shift 2
    echo "::group::$name"
    [ -n "$expect" ] && rm -f "$OUT/$expect"
    "$APP" "$@" > "$OUT/$name.stdout" 2>&1
    local code=$?
    local ok=1
    [ "$code" -eq 0 ] || ok=0
    if [ -n "$expect" ] && [ ! -s "$OUT/$expect" ]; then
        echo "missing or empty output: $expect"
        ok=0
    fi
    cat "$OUT/$name.stdout"
    case "$expect" in *.txt) [ -f "$OUT/$expect" ] && cat "$OUT/$expect" ;; esac
    echo "::endgroup::"
    if [ "$ok" -eq 1 ]; then
        echo "PASS  $name"
        PASSED+=("$name")
    elif [[ "$OPTIONAL" == *" $name "* ]]; then
        echo "WARN  $name (exit $code, optional)"
        WARNED+=("$name")
    else
        echo "FAIL  $name (exit $code)"
        FAILED+=("$name")
    fi
}

# A WAV that holds more than silence: some byte after the header is non-zero
check_wav_audible() {
    local name="$1" wav="$2"
    if [ -s "$wav" ] && [ "$(wc -c < "$wav")" -gt 100000 ] \
        && tail -c +101 "$wav" | head -c 2000000 | LC_ALL=C tr -d '\000' | head -c 1 | grep -q .; then
        echo "PASS  $name"
        PASSED+=("$name")
    else
        echo "FAIL  $name ($wav is missing, tiny or silent)"
        FAILED+=("$name")
    fi
}

# --- offline self-tests: exit 0 = every check passed ------------------------------------------
run undo         undo.txt       --undotest      "$OUT/undo.txt"
run transpose    transpose.txt  --transposetest "$OUT/transpose.txt"
run duplicate    duplicate.txt  --duplicatetest "$OUT/duplicate.txt"
run scale        scale.txt      --scaletest     "$OUT/scale.txt"
run melodic      melodic.txt    --melodictest   "$OUT/melodic.txt"
run slicekeys    slicekeys.txt  --slicekeystest "$OUT/slicekeys.txt"
run samplepreview samplepreview.txt --samplepreviewtest "$OUT/samplepreview.txt"
run append       append.txt     --appendtest    "$OUT/append.txt"
run range        range.txt      --rangetest     "$OUT/range.txt"
run mutesolo     mutesolo.txt   --mutesolotest  "$OUT/mutesolo.txt"
run scope        scope.png      --scopetest     "$OUT/scope.png"
run mixer        mixer.png      --mixertest     "$OUT/mixer.png"
run playhead     playhead.png   --playheadtest  "$OUT/playhead.png"
run tune         tune.png       --tunetest      "$OUT/tune.png"

# --- mac: Apple's Audio Unit editors survive their window being opened and closed ----------------
if [ "$(uname)" = Darwin ]; then
    NSZombieEnabled=YES run auwindow auwindow.txt --auwindowtest "$OUT/auwindow.txt"
fi

# --- project save + reload, then a render of the reloaded project -----------------------------
run project      project.ltproj --projecttest   "$OUT/project.ltproj"
run projectload  project-load.wav --projectload "$OUT/project.ltproj" "$OUT/project-load.wav"
check_wav_audible projectload-audible "$OUT/project-load.wav"

# --- UI + audio smoke tests --------------------------------------------------------------------
run snapshot     snapshot.png   --snapshot      "$OUT/snapshot.png"
run helpsnapshot helpsnapshot.png --helpsnapshot "$OUT/helpsnapshot.png"
run render       render.wav     --render        "$OUT/render.wav"
check_wav_audible render-audible "$OUT/render.wav"

# --- Cmajor: the bundled engine loads, the bundled patches are found, build and make sound --------
if [ "${LT_TEST_CMAJOR:-0}" = 1 ]; then
    run cmajor       cmajor.txt     --cmajortest     "$OUT/cmajor.txt"
    check_wav_audible cmajor-audible "$OUT/cmajor.wav"
    run cmajorview   cmajorview.txt --cmajorviewtest "$OUT/cmajorview.txt"
fi

echo
echo "passed: ${#PASSED[@]}   failed: ${#FAILED[@]}   optional-failed: ${#WARNED[@]}"
[ ${#WARNED[@]} -gt 0 ] && echo "optional failures: ${WARNED[*]}"
if [ ${#FAILED[@]} -gt 0 ]; then
    echo "FAILED: ${FAILED[*]}"
    exit 1
fi
exit 0
