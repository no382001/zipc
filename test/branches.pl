colour(red).
colour(green).
colour(blue).

t1(X) :- ( colour(X) -> true ; X = none ).
t2(X) :- ( colour(X), X = green -> true ; X = none ).
t3(X) :- ( colour(nope) -> X = yes ; X = no ).
t4(X) :- ( X = 1 ; X = 2 ; X = 3 ).
t5(X) :- ( colour(X), ! ; X = other ).
t5(last).
t6(X) :- colour(X), ( X = green -> ! ; true ).
t6(last).
t7(X) :- \+ colour(X).
t8 :- \+ ( colour(X), !, X = green ).
t9(X, Y) :- colour(X), ( X = red -> Y = r ; X = green -> Y = g ; Y = b ).
t10(X) :- ( colour(X), ! -> true ; true ).
t10(last).
t11(X) :- ( colour(X) ; X = extra ), \+ X = green.
t12(X) :- call(( colour(X), ! )).
t12(last).
t13(X) :- ( ( colour(X) ; X = more ) -> true ; X = none ).
t14(L) :- ( true ; L = [] ), ( L = [a] ; L = [b] ).
t15(X) :- ( \+ colour(X) -> X = free ; X = bound ).
t16(X) :- ( colour(X) -> ( X = red -> ! , fail ; true ) ; true ).
t16(last).
t17(X, Y) :- ( X = 1, ( Y = a ; Y = b ) ; X = 2, Y = c ).
t18(R) :- ( colour(C), \+ C = red -> R = C ; R = none ).
t19(X) :- colour(X), \+ \+ X = blue.
t20(X) :- ( fail ; X = 1 ).
?- t1(X).
?- t2(X).
?- t3(X).
?- t4(X).
?- t5(X).
?- t6(X).
?- t7(X).
?- t7(purple).
?- t8.
?- t9(X,Y).
?- t10(X).
?- t11(X).
?- t12(X).
?- t13(X).
?- t14(L).
?- t15(X).
?- t15(red).
?- t16(X).
?- t17(X,Y).
?- t18(R).
?- t19(X).
?- t20(X).
?- (colour(X), X = green -> Y = y ; Y = n).
?- (colour(X) ; X = q), \+ X = red.
?- \+ colour(purple).
?- colour(X), (X = green, ! ; true).
