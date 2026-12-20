Server Design
=============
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

Assumed Deployment Model
------------------------
The server design assumes that the servers will be deployed as
Kubernetes Deployments, with at least 2 replicas in each 
Deployment. A Gateway would sit in front of the SquadProxy for
game clients to connect to, but inter-service communication 
would just use K8s Service interfaces.

Assumed Persistance Model
-------------------------
Server implementations should assume as little as possible
about the perisiance / data storage technology beyond the
ability to read and write key/value pairs. Keys are generally UUIDs, and values are generally JSON text.