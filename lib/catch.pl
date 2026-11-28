% throw/1 unwinds to the first clause's frame, and only it enters the second.
catch(G, _, _) :- '$choice'(B), '$call_body'(G, B), '$catch_exit'(B).
catch(_, _, R) :- '$caught', call(R).
