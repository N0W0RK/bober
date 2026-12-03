# bober test: a file's log locked while its tests run and freed after, kept or not; no pin of the image left by a
# report kept, which its launcher would have removed; files whose paths differ by / and _ run at once each with a report
# of their own; the test files of a package built as one program, but where one does not compile, each alone.
mkdir locks paths paths/x group
cat > locks/a.test.bob <<'X'
import { open } from "std/fs"

test "a" { assert !open("build/tmp/locks%2Fa.test.bob.log", "a").lock(false, false) } // its own, held
X
cat > locks/b.test.bob <<'X'
import { open } from "std/fs"

test "b" { assert open("build/tmp/locks%2Fa.test.bob.log", "a").lock(false, false) } // a's, which ran before
X
"$bober" test -O1 -j 1 locks
echo >> locks/b.test.bob
"$bober" test -O1 -j 1 locks # a's report kept
ls build | grep -c '^image\.so\..*\.run$' || true
echo 'test "a" { assert true }' > paths/x/y.test.bob
echo 'test "b" { assert true }' > paths/x_y.test.bob
"$bober" test -O1 -j 2 paths
for log in build/tmp/paths*.log; do sed -n 1p "$log"; done
echo '{ "name": "@test/group" }' > group/bober.pkg
echo 'test "a" { assert true }' > group/a.test.bob
echo 'test "b" { assert nope }' > group/b.test.bob
"$bober" test -O1 group || echo "exit $?"
