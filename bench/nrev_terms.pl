X = X.

app([], L, L).
app([H|T], L, [H|R]) :- G = app(T, L, R), app(T, L, R).

nrev([], []).
nrev([H|T], R) :- G1 = nrev(T, RT), G2 = app(RT, [H], R), nrev(T, RT), app(RT, [H], R).

range(N, N, [N]) :- !.
range(I, N, [I|T]) :- I < N, I1 is I + 1, range(I1, N, T).

times(N) :- N > 0.
times(N) :- N > 1, N1 is N - 1, times(N1).

main(N) :- times(N), range(1, 300, L), G = nrev(L, _), nrev(L, _), fail.
main(_).

?- main(200).
