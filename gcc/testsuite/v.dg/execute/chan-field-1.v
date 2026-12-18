// A channel field left out of a struct literal is a channel of its own,
// which has no buffer, as with the official compiler.
struct Abc {
	def Def
}

struct Def {
	ch chan string
}

fn main() {
	abc1 := Abc{Def{}}
	println(abc1)
	abc2 := Abc{}
	println('${abc1}' == '${abc2}')
	d := Def{}
	t := spawn fn [d] () {
		d.ch <- 'x'
	}()
	println(<-d.ch)
	t.wait()
	println(d.ch.len)
	println(d.ch.cap)
	e := Def{
		ch: chan string{cap: 2}
	}
	println(e)
}

// { dg-do run }
// { dg-output-file "chan-field-1.out" }
