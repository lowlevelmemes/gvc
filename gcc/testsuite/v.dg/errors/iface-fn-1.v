// { dg-do compile }
// A function is neither cast to an interface nor an argument for one, as with
// the official compiler, which lets other places hold it.

interface Any {}

type Handler = fn () int

fn (h Handler) serve() int {
	return h() + 1
}

interface Server {
	serve() int
}

fn five() int {
	return 5
}

fn run(a Any) {}

fn serve(s Server) {}

fn many(a ...Any) {}

fn main() {
	_ := Any(five) // { dg-error "cannot implement interface 'Any' using a function" }
	_ := Server(Handler(five)) // { dg-error "cannot implement interface 'Server' using a function" }
	run(five) // { dg-error "cannot implement interface 'Any' using a function" }
	serve(Handler(five)) // { dg-error "cannot implement interface 'Server' using a function" }
	many(1, five)
	mut l := []Any{}
	l << five
	println(l.len)
}
