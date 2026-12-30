# Agent Guide MCP Commands Point At The Sibling Checkout

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Do the MCP registration commands in the agent guide point at the checkout that holds their scripts?

**Evidence:** `AGENTS.md:300-301` registers `rag-mcp.py` with `RAG_PROJECT_DIR=/home/diogo/Zith` and `RAG_INDEX_DIR=/home/diogo/Zith/.rag-index`, and runs `python3 /home/diogo/Zith/scripts/rag-mcp.py`. `docs/memsearch-mcp.md:63` runs `python3 /home/diogo/Zith/scripts/memsearch-mcp.py` with `MEMSEARCH_PROJECT_DIR=/home/diogo/Zith`. In this workspace `scripts/rag-mcp.py` and `scripts/memsearch-mcp.py` exist only under `/home/diogo/Zith--`; `/home/diogo/Zith/scripts/` has neither. `/home/diogo/Zith` is the sibling language checkout, not this compiler. Across `docs/` and `memory/` about 453 lines in 28 files use the `/home/diogo/Zith/` prefix, and most refer to code in this checkout.

**Decision:** Owner must decide which checkout the agent guide and the MCP docs should name, and then update `AGENTS.md` and `docs/memsearch-mcp.md` together. Either the commands use the `Zith--` path, or the sibling checkout gets these scripts. No change in this reconciliation.

**Dossier:** `rg -c "/home/diogo/Zith/" docs memory AGENTS.md` on the 2026-12-28 tree. Scripts located with `test -e` in both checkouts.
