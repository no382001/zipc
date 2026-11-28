colour(red).
colour(green).
colour(blue).

check(red).
check(green).
check(blue) :- throw(b).

q(X) :- colour(X), check(X).

found :- colour(X), X = green, throw(found(X)).

inc(X, Y) :- Y is X + 1.

t :- throw(x).

count(0) :- !.
count(N) :- catch(t, x, true), N1 is N - 1, count(N1).

?- catch(throw(a), E, true).
?- catch(throw(f(X, Y, X)), E, true).
?- catch(throw([1, 2, f(A, A)]), [_, Two|T], true).
?- catch(found, found(Y), true).
?- catch(catch(throw(a), b, true), E, true).
?- catch(catch(throw(inner), outer, true), inner, Y = ok).
?- catch(catch(throw(a), E, throw(b(E))), F, true).
?- catch(colour(X), _, true).
?- catch((colour(X), !), _, true).
?- catch((X = 1 ; X = 2), _, true).
?- catch(throw(a), E, (X = 1 ; X = 2)).
?- catch((X = a, throw(t)), t, true).
?- catch(throw(f(1)), f(X), true).
?- catch((colour(X), throw(t(X))), t(Y), true).
?- catch(q(X), b, Y = c).
?- catch((catch(colour(X), _, Y = inner), throw(o)), o, Y = outer).
?- catch(colour(X), E, true), catch(throw(X), C, true).
?- catch(call((colour(X), throw(c(X)))), c(Y), true).
?- call(catch(throw(a), E, true)).
?- catch(G, E, true).
?- catch(throw(_), error(E, _), true).
?- catch(atom_codes(1, L), error(E, C), true).
?- catch(nosuch, E, true).
?- catch(inc(Y, X), error(E, _), true).
?- catch(inc(f(1), X), error(E, _), true).
?- count(100000).
