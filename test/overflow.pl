len([], 0).
len([_|T], N) :- len(T, M), N is M + 1.

big(N, [N|T]) :- N > 0, !, M is N - 1, big(M, T).
big(_, []).

deep(0) :- !.
deep(N) :- M is N - 1, deep(M), id.
id.

bind_all([]).
bind_all([x|T]) :- bind_all(T).

trail(N) :- vars(N, L), member_c(_), bind_all(L).
vars(0, []) :- !.
vars(N, [_|T]) :- M is N - 1, vars(M, T).
copy([], []).
copy([_|T], [_|U]) :- copy(T, U).
member_c(_).
member_c(_).

?- catch(big(100000, _), error(E, C), true).
?- catch(deep(100000), error(E, C), true).
?- catch(trail(5000), error(E, C), true).
?- catch(trail(5000), error(E, C), true), trail(100).
?- catch(big(100000, _), error(resource_error(R), _), true), big(10, L).
?- catch(catch(deep(100000), nomatch, true), error(E, _), true).
?- catch((big(7000, L), throw(L)), E, true).
