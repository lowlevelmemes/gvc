module attrmod

@[attribute]
pub struct Route {
pub:
	path  string
	count int
}

pub struct Box {
pub:
	value int @[Route('module', count: 9)]
}
