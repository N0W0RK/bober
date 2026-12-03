# A union of more than 256 classes, which a tag byte does not tell apart, holds each at every level.
i=0
names=
news=
while [ $i -le 256 ]; do
	echo "class C$i { n(): i32 { return $i } }"
	names="$names${names:+ | }C$i"
	news="$news${news:+, }new C$i()"
	i=$((i + 1))
done > main.bob
cat >> main.bob <<X
interface N { n(): i32 }
class Held[T] {
	v: T

	constructor(v: T) { this.v = v }
}
function main() {
	const xs: ($names)[] = [$news]
	let wrong = 0
	for (const i of 0 ... 256) {
		const x: N = new Held[$names](xs[i]).v
		wrong += if (x.n() == i) 0 else 1
	}
	print(\`\${wrong}\`)
}
X
for level in -O1 -O2 -release; do
	"$bober" run $level main.bob
done
