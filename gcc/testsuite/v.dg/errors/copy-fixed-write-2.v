// The arrays that a mutable copy of an immutable value shares with it
// cannot be changed through it outside unsafe, as with the official
// compiler, also where they are reached through fixed arrays and structs
// that the copy holds.
struct Hero {
mut:
	skills  [4]int
	choices []int
}

struct Party {
mut:
	leader Hero
	team   [2]Hero
	names  []string
}

fn change(party Party) {
	mut trained := party
	trained.leader.skills[0] = 5
	trained.leader.choices[0] = 1 // { dg-error "aliases mutable data from an immutable value" }
	trained.team[1].choices[0] = 2 // { dg-error "aliases mutable data from an immutable value" }
	unsafe {
		trained.leader.choices[0] = 3
	}
}

fn main() {
	change(Party{})
}
