# Test files of worlds built in part: of two packages, one inside the other, given in turn, each keep their own world's
# facts once all were edited; a file of one runs the tests it holds as edited.
mkdir -p worlds/sub part
echo '{ "name": "@test/worlds" }' > worlds/bober.pkg
echo '{ "name": "@test/sub" }' > worlds/sub/bober.pkg
echo 'export function one(): i32 { return 1 }' > worlds/lib.bob
for edit in '' 'const edited = 1'; do
	printf 'import { one } from "./lib"\n\ntest "a" { assert one() + 1 == 2 }\n\n%s\n' "$edit" > worlds/a.test.bob
	printf 'function f(): i32 { return 7 }\n\ntest "s" { assert f() + 1 == 8 }\n\n%s\n' "$edit" > worlds/sub/s.test.bob
	printf 'import { one } from "./lib"\n\ntest "z" { assert one() + 6 == 7 }\n\n%s\n' "$edit" > worlds/z.test.bob
	"$bober" test -O1 worlds
done
echo '{ "name": "@test/part" }' > part/bober.pkg
echo 'export function one(): i32 { return 1 }' > part/lib.bob
for t in '' 'test "b" { assert one() == 2 }' 'const k = 1'; do
	printf 'import { one } from "./lib"\n\ntest "a" { assert one() == 1 }\n\n%s\n' "$t" > part/a.test.bob
	"$bober" test -O1 part || echo "exit $?"
done
