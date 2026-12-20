The server design is intended to be distributed and scalable.

The game client always interacts with the SquadProxy server, which is authoritative for squad state
and holds caches of state for other servers. In the event of a disagreement between local game client
state and the SquadProxy state, the SquadProxy wins.

The common API methods supported are POST (create), GET (read) and PATCH (partial update). PUT and
DELETE are discouraged; use a status field for soft delete if needed.

Each game client will interact with exactly one SquadProxy server, and a single SquadProxy can handle
multiple game clients. 

Behind the SquadProxy we will have dedicated servers handling specific persistent data. We may have Journal Servers, Battle
servers, inventory servers, etc.

Every data type is distinct and self-contained, with only the IDs of referenced types stored, though 
servers can hold cached copies of data from other servers for performance reasons.