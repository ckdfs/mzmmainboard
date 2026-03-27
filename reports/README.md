# Reports Index

Use this folder for phase-level execution notes and only the evidence that is worth keeping with the repository.

## Layout
- `phase-XX.md`: the canonical report for each delivery phase
- `generated/`: generated artifacts that are still useful as durable evidence or derived data

## Keep Here
- acceptance results and measured values summarized in a phase report
- durable generated artifacts that are referenced by a report

## Do Not Keep Here By Default
- raw UART capture logs
- temporary CSV exports from one-off bench scans
- ad-hoc scope screenshots or plotting outputs

If a transient artifact matters long-term, summarize the important result in `phase-XX.md` and only keep the raw file when it materially improves traceability.
