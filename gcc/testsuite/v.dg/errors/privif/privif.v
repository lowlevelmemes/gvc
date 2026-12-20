// The module of errors/iface-private-2.v: an interface that it keeps private.
module privif

interface Sink {
	name() string
}

pub fn give(s Sink) string {
	return s.name()
}

pub fn give_ref(s &Sink) string {
	return 'ref'
}

pub fn give_mut(mut s Sink) string {
	return s.name()
}

pub fn give_opt(s ?Sink) string {
	return 'opt'
}
