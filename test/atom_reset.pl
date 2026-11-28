num(I, _, I).
num(I, N, J) :- I < N, I1 is I + 1, num(I1, N, J).

fresh(I, A) :- number_codes(I, Cs), atom_codes(A, [0'a|Cs]).

many(N) :- num(0, N, I), fresh(I, _), fail.
many(_).

keep(A) :- fresh(7, A).

?- many(5000).
?- many(5000), keep(A).
?- keep(A), many(5000), atom_codes(A, Cs).
?- catch((fresh(42, A), throw(A)), B, true).
?- catch((fresh(43, A), throw(f(A, x))), f(B, C), true).
?- catch((fresh(44, A), throw(A)), B, true), many(3000), atom_codes(B, Cs).
?- catch(catch((fresh(45, A), throw(A)), nomatch, true), B, true), many(3000), atom_codes(B, Cs).
?- num(0, 2, I), fresh(I, A).
?- fresh(9, A), num(0, 1, _), fresh(10, B), !, fresh(11, C).
