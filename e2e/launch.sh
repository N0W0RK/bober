# A program built at each level in turn, each build linking its own of the units of a module the image holds side by
# side, prints the same.
printf 'import { Box, named } from "./dep"\n\nclass A { name(): string { return "a" } }\n
function main() { print(`${new Box[i32](1).v} ${new Box[string]("s").v} ${named(new A())}`) }\n' > main.bob
printf 'export class Box[T] {\n\tv: T\n\n\tconstructor(v: T) { this.v = v }\n}\n
export interface Named { name(): string }\n\nexport function named(x: Named): string { return x.name() }\n' > dep.bob
for o in -O1 -O2 -O1 -release -O2 -release; do
	"$bober" run $o main.bob
done
