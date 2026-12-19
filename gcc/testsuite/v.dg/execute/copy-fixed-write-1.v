// As with the official compiler, a mutable copy of an immutable value
// holds copies of the fixed arrays and the structs in it, which can be
// changed without touching the value, while the arrays that it shares with
// the value cannot be changed through it.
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

fn trained_party_total(party Party) int {
	mut trained := party
	trained.leader.skills[0] = 5
	trained.team[1].skills[2] = 7
	return trained.leader.skills[0] + trained.team[1].skills[2]
}

fn main() {
	party := Party{
		leader: Hero{
			skills: [1, 1, 1, 1]!
		}
		names:  ['a']
	}
	println(trained_party_total(party))
	println(party.leader.skills)
	println(party.team[1].skills)
}

// { dg-output-file "copy-fixed-write-1.out" }
