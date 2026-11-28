t(V) :- member_(V, [_, 1, -3, a, [], 'hello world', f(x), [1,2], g(_), "ab"]).
member_(X, [X|_]).
member_(X, [_|T]) :- member_(X, T).
?- t(V), var(V).
?- t(V), nonvar(V), integer(V).
?- t(V), atom(V).
?- t(V), atomic(V).
?- t(V), compound(V).
?- t(V), callable(V).
?- t(V), is_list(V).
?- t(V), ground(V).
?- t(V), number(V).
?- X = [a|X], is_list(X).
?- a == a, \+ a == b, f(X) == f(X), \+ f(X) == f(Y), X \== Y.
?- a \= b, \+ a \= a, \+ f(X) \= f(1), var(X).
?- compare(O, 1, a), compare(P, a, b), compare(Q, f(a), g), compare(R, X, 1), compare(S, f(a, b), f(a, c)), compare(T, x, x).
?- compare(O, [1], f(1)), compare(P, [1], '.'(1, [])), compare(Q, 2, 10), compare(R, -1, 0), compare(S, abc, abd), compare(U, zz, 'Za').
?- X @< 1, 1 @< a, a @< f(_), \+ b @< a, a @=< a, b @>= a, b @> a.
?- compare(<, 1, 2).
?- compare(=, 1, 2).
?- catch(compare(foo, 1, 2), E, true).
?- catch(compare(1, 1, 2), E, true).
?- compare(O, f(X, Y), f(X, Z)).
