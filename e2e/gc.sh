# Refs held across collections that move them: of a function holding many over many calls at -O2, in an object; of
# main at -release, though libunwind does not know main's caller.
{
	printf 'class P {\n\tx: i64 = 0\n}\n\nlet last: P[] = []\n\n'
	printf 'function churn() {\n\tconst ps: P[] = []\n\tfor (const i of 0 ... 16383) {\n\t\tps.push(new P())\n\t}\n\tlast = ps\n}\n\n'
	echo 'function made(): P[] {'
	i=0
	while [ $i -lt 200 ]; do
		printf '\tconst p%d = new P()\n\tp%d.x = %d\n\tchurn()\n' $i $i $i
		i=$((i + 1))
	done
	printf '\tconst ps: P[] = []\n'
	i=0
	while [ $i -lt 200 ]; do
		printf '\tps.push(p%d)\n' $i
		i=$((i + 1))
	done
	printf '\treturn ps\n}\n\n'
	printf 'function main() {\n\tlet sum: i64 = 0\n\tfor (const p of made()) {\n\t\tsum += p.x\n\t}\n\tprint(`${sum}`)\n}\n'
} > many.bob
"$bober" run -O2 many.bob
cat > held.bob <<'X'
class Box {
	v = 0
	next: Box | null = null
}

function main() {
	let head: Box | null = null
	for (const i of 0 ... 3000000) {
		const b = new Box()
		b.v = i
		b.next = if (i % 1000 == 1) null else head
		head = b
	}
	let n = 0
	while (head != null) {
		n += head.v & 1
		head = head.next
	}
	print(`${n}`)
}
X
"$bober" run -release held.bob
