# Proposals and design contracts

Status describes the **document**, not the implementation state of every item in
it. Unless a document identifies a completed gate, check the current code and
tests before treating a proposal as shipped behavior.

## Adopted contracts with staged implementation

| Area | Record | Scope |
| --- | --- | --- |
| PlussMic | [Architecture blueprint](../../PlussMic/docs/ARCHITECTURE_BLUEPRINT.md) | Common 1D, 2D, and 3D data model; implementation is staged. |
| PlussMic | [Operation-policy inventory](../../PlussMic/docs/POLICY_AUDIT.md) | Decision families and existing contracts; unresolved choices remain. |
| Calculus | [Function and operator contract](../PLUSS_CALCULUS_IMPLEMENTATION_BLUEPRINT.md) | Normative design for reusable mathematical functions. |

## Working implementation plans

| Area | Record | Scope |
| --- | --- | --- |
| PlussMic | [Catalog parity](../../PlussMic/docs/CATALOG_PARITY_PLAN.md) | DataFrame delegation and ragged coordination. |
| PlussMic | [Registry parity](../../PlussMic/docs/REGISTRY_PARITY_PLAN.md) | Mixed-kind bookkeeping and Catalog coordination. |
| CodeM | [Autodiff parity](../CODEM_AUTOGRAD_TORCH_PARITY_BLUEPRINT.md) | CPU-first behavior and validation plan. |
| CodeM | [MPS roadmap](../CODEM_MPS_TORCH_PARITY_ROADMAP.md) | Backend work and checks. |
| CodeN | [CPU performance blueprint](../CODEN_CPU_PERFORMANCE_BLUEPRINT.md) and [execution tracker](../CODEN_CPU_PERFORMANCE_EXECUTION_TRACKER.md) | Performance targets and progress notes. |
| PlussAI | [NodeJ maturity](../PLUSSAI_NODEJ_ML_MATURITY_PLAN.md), [results validation](../PLUSSAI_RESULTS_PARITY_VALIDATION_BLUEPRINT.md), and [API reference plan](../PLUSSAI_SKLEARN_STYLE_API_REFERENCE_PLAN.md) | Modeling and documentation work. |
| PlussAI | [Lymph redesign](../../PlussAI/Lymph/LYMPH_REDESIGN_PLAN.md), [general ML expansion](../../PlussAI/Lymph/LYMPH_GENERAL_ML_EXPANSION_PLAN.md), and [workflow plan](../../PlussAI/Lymph/demos/LYMPH_WORKFLOW_RIVAL_PLAN.md) | Lymph design and examples. |
| PlussQit | [Roadmap](../../PlussQit/docs/ROADMAP.md) | Core space milestones. |
| PlussTils | [Documentation plan](../../PlussTils/docs/DOC_PLAN.md) | Documentation work. |
| Core | [Handle roadmap](../HANDLE_IMPLEMENTATION_ROADMAP.md) | Handle implementation steps. |

## Drafts and future directions

| Area | Record | Scope |
| --- | --- | --- |
| CodeM | [Traverse queue](../CODEM_TRAVERSE_QUEUE_LAZY_BLUEPRINT.md) | Draft; document says implementation has not started. |
| PlussAI | [Ice](../../PlussAI/Ice/ICE_BLUEPRINT.md) and [NodeB](../../PlussAI/NodeB/NODEB_BLUEPRINT.md) | Design proposals; verify current APIs separately. |
| PlussTils | [Adoption blueprint](../PLUSSTILS_ADOPTION_BLUEPRINT.md) and [PlussBI redesign](../../PlussTils/src/PlussBI/REDESIGN_BLUEPRINT.md) | Planning documents. |
| Future space | [PlussHpc](../PLUSSHPC_BLUEPRINT.md) | Proposed seventh space; not an implementation claim. |
