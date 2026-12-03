# -release, after an edit, makes anew what another module's changed function changes of it: the catch of a call that
# now throws, a copy of a function whose closure changed.
lib() {
	printf 'export function step(n: i32): i32 {\n'
	printf "$1"
	printf '\tlet s = n\n'
	i=0
	while [ $i -le 20 ]; do
		printf '\ts = s / 2 + %d\n' $i # of small ops or more, so no copy of main's module
		i=$((i + 1))
	done
	printf '\treturn s\n}\n'
}
lib '' > lib.bob
cat > main.bob <<'X'
import { step } from "./lib"

function twice(n: i32): i32 { return step(n) * 2 }

function main() {
	try {
		print(`${twice(1)}`)
	} catch (e: string) {
		print(e)
	}
}
X
"$bober" run -release main.bob
lib '\tif (n > 0) {\n\t\tthrow "thrown"\n\t}\n' > lib.bob
"$bober" run -release main.bob
echo 'export function f(xs: i32[]): i32 { return xs.map(x => x + 1)[0] }' > f.bob
printf 'import { f } from "./f"\n\nfunction main() {\n\tprint(`${f([1])}`)\n}\n' > copies.bob
"$bober" run -release copies.bob
echo 'export function f(xs: i32[]): i32 { return xs.map(x => x + 2)[0] }' > f.bob
"$bober" run -release copies.bob
