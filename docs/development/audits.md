# Audits and historical snapshots

An audit records the state at the time it was run. Closed inventory gates do
not close separate signature, behavior, or platform gates. Rerun the named
checks and update the dated report when making a current claim.

| Record | What it establishes | Current limitation |
| --- | --- | --- |
| [PlussMic 1D parity audit](../../PlussMic/docs/PARITY_AUDIT.md) | The method-name inventory was closed on 2026-11-29, with documented structural differences. | Signature and semantic checks remain separate; page counts are historical. |
| [PlussMic method parity audit](../../PlussMic/docs/METHOD_PARITY_AUDIT.md) | Behavioral comparison dated 2026-12-02. | Its findings and decisions are a snapshot, not an automatic pass for later source changes. |
| [PlussMic policy audit](../../PlussMic/docs/POLICY_AUDIT.md) | Inventory of policy families and decisions. | It records open choices and does not change public defaults. |
| [Optimizer findings](../../OPTIMIZER_AUDIT_FINDINGS.md) | Reproduction cases and findings for optimizer behavior. | Findings include work to verify or resolve; inspect their individual status. |
| [Error-message audit](../error_audit.md) | Output from `tools/audit_errors.py`. | Counts are a snapshot; rerun the script for current totals. |
