colour(red).
colour(green).
colour(blue).

call1(G) :- call(G).

?- call(colour(X)).
?- call((colour(X), X = green)).
?- call((X = 1 ; X = 2)).
?- call((colour(X) -> Y = yes ; Y = no)).
?- call((colour(nope) -> Y = yes ; Y = no)).
?- call((colour(X) -> true)).
?- call((colour(nope) -> true)).
?- call(\+ colour(nope)).
?- call(\+ colour(red)).
?- call((colour(X), !)).
?- colour(X), call(!).
?- call(((colour(X), !) ; X = other)).
?- call((colour(X), (X = green -> ! ; fail))).
?- call((colour(X), call(!))).
?- call(((colour(X), !) -> Y = X ; Y = none)).
?- call(\+ (colour(X), !, X = green)).
?- call(true).
?- call(fail).
?- call1((X = a ; X = b)).
?- call1(call((X = a ; X = b))).
?- call1(call1(colour(X))).
?- '$call'((X = 1 ; X = 2)).
