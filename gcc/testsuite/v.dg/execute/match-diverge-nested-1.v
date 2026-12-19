// As with the official compiler, a branch of an if or match expression
// whose value is a nested match or if, all of whose branches exit, exits
// too.
type Operand = i8 | u8

struct Instruction {
	src Operand
	dst Operand
}

fn check(itn Instruction) !bool {
	return match itn.dst {
		u8 {
			match itn.src {
				u8 {
					res := if itn.src != 0 { true } else { false }
					return res
				}
				else {
					return error('bad src')
				}
			}
		}
		else {
			if itn.src is i8 {
				return error('i8 src')
			} else {
				panic('bad dst')
			}
		}
	}
}

fn pick(n int) string {
	return if n > 0 {
		match n {
			1 { return 'one' }
			else { return 'many' }
		}
	} else {
		'none'
	}
}

fn main() {
	println(check(Instruction{ src: u8(1), dst: u8(2) })!)
	println(check(Instruction{ src: u8(0), dst: u8(2) })!)
	println(check(Instruction{ src: i8(1), dst: u8(2) }) or { false })
	check(Instruction{ src: i8(1), dst: i8(2) }) or { println(err) }
	println(pick(1))
	println(pick(5))
	println(pick(0))
}

// { dg-output-file "match-diverge-nested-1.out" }
