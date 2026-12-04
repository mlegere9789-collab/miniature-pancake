# Autodesk Forma voice-of-customer: BLOCKED, no evidence collected

Status: incomplete. This file records a blocked run, not research results.

## What happened

- The first six WebSearch calls (standard mode) were all refused. The shared
  per-turn search budget (200 calls across every agent in the workflow) was
  already used up before this researcher made its first call.
- Direct page fetches were then tried once each for g2.com, forums.autodesk.com
  and trustradius.com. All three failed to resolve: those hosts are outside this
  session's allowed network domains.
- Searching through other routes (curl to a search engine, third-party readers,
  archives) is barred by the tool notice, so none was attempted.

## Consequence

No search result or page was seen, so there is no real source URL behind any
complaint, request or interface finding. The quality rules forbid inventing
items or padding, so these deliverables were not produced:

- voc/forma/pain.jsonl (target 60 to 120): 0 items
- voc/forma/requests.jsonl (target 40 to 80): 0 items
- voc/forma/ui.jsonl (target 40 to 80): 0 items
- parity/register/forma/PAIN.jsonl, REQ.jsonl, UX.jsonl: not created, 0 rows

The register is unchanged and still validates with 0 errors.

## What is needed to finish

Either of these unblocks the run:

1. Restore WebSearch budget (raise CLAUDE_CODE_MAX_WEB_SEARCHES_PER_SESSION, or
   rerun when other agents are idle). The planned 70-search sweep covers the
   Autodesk forums and idea board, Reddit, G2, Capterra, TrustRadius,
   comparison articles, and Revit/Rhino interoperability and pricing threads.
2. Allow these hosts for fetching: www.g2.com, forums.autodesk.com,
   www.trustradius.com, plus reddit.com and the Autodesk feedback site.

## Search angles queued for the rerun

Analysis accuracy and trust (sun, wind, noise, daylight), Revit and Rhino
round-trip gaps, access and pricing (Architecture, Engineering and Construction
Collection bundle versus standalone), early-design workflow gaps (massing
control, programme and area editing, parking and unit-mix tools), terrain and
context data coverage outside covered regions, the Spacemaker to Forma rebrand
transition, extension and API limits, performance on large sites, and
collaboration and permissions.
