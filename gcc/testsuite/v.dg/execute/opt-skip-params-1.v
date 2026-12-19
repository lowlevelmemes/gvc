// As V's documentation has it, the fields of the struct of the last
// parameter may be given by name after leaving out options before it.
enum Mode {
	slow
	fast
}

@[params]
struct Params {
	key   string
	count int = 7
	mode  Mode
}

fn one(id string, opt ?string, params Params) string {
	return '${id} [${opt or { 'none' }}] [${params.key}]'
}

fn two(id string, a ?string, b ?int, params Params) string {
	return '${id} ${a or { 'none' }} ${b or { -1 }} ${params.key} ${params.count} ${params.mode}'
}

fn three(id string, a ?string, b ?int, c ?f64, params Params) string {
	return '${id} ${a or { 'none' }} ${b or { -1 }} ${c or { -1.5 }} ${params.key} ${params.count} ${params.mode}'
}

fn by_ref(opt ?string, params &Params) string {
	return '${opt or { 'none' }} ${params.key}'
}

fn generic[T](x T, opt ?T, params Params) string {
	return '${x} ${opt or { x }} ${params.key}'
}

struct Receiver {
	name string
}

fn (r Receiver) method(opt ?int, params Params) string {
	return '${r.name} ${opt or { -1 }} ${params.key} ${params.count}'
}

fn (r Receiver) method_two(a ?string, b ?int, params Params) string {
	return '${r.name} ${a or { 'none' }} ${b or { -1 }} ${params.key} ${params.count} ${params.mode}'
}

fn (r Receiver) method_three(a ?string, b ?int, c ?f64, params Params) string {
	return '${r.name} ${a or { 'none' }} ${b or { -1 }} ${c or { -1.5 }} ${params.key} ${params.count} ${params.mode}'
}

fn main() {
	println(one('42', key: '0'))
	println(one('42', none, key: '0'))
	println(one('42', 'x', key: '0'))
	println(one('42'))
	println(two('x', key: 'k'))
	println(two('x', mode: .fast))
	println(two('x', 'a', key: 'k'))
	println(two('x', 'a', 5, key: 'k'))
	println(two('x', 'a', key: 'k', count: 3, mode: .fast))
	println(two('x', none, 5, key: 'k', count: 3, mode: .fast))
	println(three('x', 'a', key: 'k', count: 3, mode: .fast))
	println(three('x', none, 5, key: 'k', count: 3, mode: .fast))
	println(by_ref(key: 'ref'))
	println(generic(1, key: 'gen'))
	println(generic('s', key: 'gen'))
	r := Receiver{'r'}
	println(r.method(key: 'k'))
	println(r.method(3, key: 'k'))
	println(r.method_two('a', key: 'k', count: 3, mode: .fast))
	println(r.method_three(none, 5, key: 'k', count: 3, mode: .fast))
	f := one
	println(f('42', key: '0'))
}

// { dg-output-file "opt-skip-params-1.out" }
