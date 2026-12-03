# An image edited twice is read by nm and codesign, of each unit's symbols once, but of no mark.
[ "$(uname)" = Darwin ] || exit 77
echo 'import { one } from "./dep"

function main() { print(`${one()}`) }' > main.bob
for n in 1 2 3; do
	echo "export function one(): i32 { return $n }" > dep.bob
	"$bober" run -O1 main.bob
done
nm -ap build/image.so > nm
grep -c 'dep\.bob\^.*:one$' nm
grep -c 'main\.bob\^.*:main$' nm
grep -c ' _~' nm || true
codesign -v build/image.so
