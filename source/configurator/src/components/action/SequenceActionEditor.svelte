<script lang="ts">
    import { untrack } from 'svelte';
    import { dndzone } from 'svelte-dnd-action';
    import type { DndEvent } from 'svelte-dnd-action';
    import { GripVerticalIcon, XIcon } from '@lucide/svelte';
    import { Dialog, Portal } from '@skeletonlabs/skeleton-svelte';
    import type { SequenceStep, BackToSingleContext } from '@model/configurator-types.ts';
    import { configuratorStore } from '@stores/configurator-store.svelte.ts';
    import { resolveStepLabel, resolveStepDeviceName } from '@utils/assignment-display.ts';
    import ActionCombobox from './ActionCombobox.svelte';

    interface Props {
        initialSteps:        SequenceStep[];
        initialName:         string;
        initialDelayMs:      number;
        initialIsNamed:      boolean;
        initialNamedId:      number | null;
        initialHasBeenNamed: boolean;
        onAssignSequence:    (steps: SequenceStep[], name: string | undefined, delayMs: number) => void;
        onBackToSingle:      (context: BackToSingleContext) => void;
    }

    let {
        initialSteps,
        initialName,
        initialDelayMs,
        initialIsNamed,
        initialNamedId,
        initialHasBeenNamed,
        onAssignSequence,
        onBackToSingle,
    }: Props = $props();

    // ── State ─────────────────────────────────────────────────────────────────

    interface OrderedStep {
        id:   number;
        step: SequenceStep;
    }

    let dndIdCounter = 0;
    const newDndId   = () => dndIdCounter++;

    // untrack() captures the prop's value at mount time only — this component
    // owns its state from that point on, independent of the parent's prop.
    let orderedSteps = $state<OrderedStep[]>(untrack(() => initialSteps).map(step => ({ id: newDndId(), step })));
    let seqName      = $state(untrack(() => initialName));
    let seqDelayMs   = $state(untrack(() => initialDelayMs));
    let isNamed      = $state(untrack(() => initialIsNamed));
    let namedId      = $state<number | null>(untrack(() => initialNamedId));
    let hasBeenNamed = $state(untrack(() => initialHasBeenNamed));

    let confirmDialogOpen = $state(false);

    let steps     = $derived(orderedSteps.map(o => o.step));
    let stepCount = $derived(orderedSteps.length);
    let stepLabel = $derived(stepCount === 1 ? '1 step' : `${stepCount} steps`);
    let isReusable = $derived(seqName.trim().length > 0);

    // ── Drag-and-drop ─────────────────────────────────────────────────────────

    function handleDndConsider(event: CustomEvent<DndEvent<OrderedStep>>) {
        orderedSteps = event.detail.items;
    }

    function handleDndFinalize(event: CustomEvent<DndEvent<OrderedStep>>) {
        orderedSteps = event.detail.items;
        markModifiedAndNotify();
    }

    // ── Helpers ───────────────────────────────────────────────────────────────

    function markModifiedAndNotify() {
        isNamed = false;
        namedId = null;
        notifySequence();
    }

    function notifySequence() {
        onAssignSequence(steps, seqName.trim() || undefined, seqDelayMs);
    }

    // ── Handlers ──────────────────────────────────────────────────────────────

    function handleAddStep(selection: SequenceStep) {
        orderedSteps = [...orderedSteps, { id: newDndId(), step: selection }];
        markModifiedAndNotify();
    }

    function handleRemoveStep(id: number) {
        orderedSteps = orderedSteps.filter(o => o.id !== id);
        markModifiedAndNotify();
    }

    function handleNameInput(event: Event) {
        const value = (event.target as HTMLInputElement).value;
        seqName = value;

        if (value.trim().length > 0) {
            hasBeenNamed = true;
        }

        notifySequence();
    }

    function handleDelayInput(event: Event) {
        const parsed = parseInt((event.target as HTMLInputElement).value, 10);
        seqDelayMs = isNaN(parsed) ? 200 : Math.max(0, parsed);
        notifySequence();
    }

    function handleBackToSingleClick() {
        if (isNamed) {
            onBackToSingle({ kind: 'named', namedSequenceId: namedId! });
            return;
        }

        if (stepCount > 1) {
            confirmDialogOpen = true;
        } else {
            doBackToSingle();
        }
    }

    function doBackToSingle() {
        confirmDialogOpen = false;
        const firstStep     = steps.length > 0 ? steps[0] : null;
        const safeFirstStep = firstStep?.kind === 'unknown' ? null : firstStep;
        onBackToSingle({ kind: 'anonymous', firstStep: safeFirstStep });
    }
</script>

<div class="seq-panel flex flex-col flex-1 min-h-0">

    <!-- Section 1: Settings -->
    <div class="seq-section shrink-0">
        <div class="section-header flex items-center justify-between px-2 py-1">
            <span class="text-xs font-semibold text-primary-600-400">Sequence settings</span>
            {#if isReusable}
                <span class="badge preset-filled-success-500 rounded-full">Reusable</span>
            {:else if isNamed}
                <span class="badge preset-tonal rounded-full">Named</span>
            {/if}
        </div>
        <div class="flex flex-col gap-2 px-2 py-2">
            <label class="label">
                <span class="label-text">Name</span>
                <input
                    class="input text-sm py-1.5"
                    placeholder="Name to make reusable…"
                    value={seqName}
                    required={hasBeenNamed || undefined}
                    oninput={handleNameInput}
                />
            </label>
            <label class="label">
                <span class="label-text">Delay</span>
                <input
                    class="input text-sm py-1.5"
                    type="number"
                    value={String(seqDelayMs)}
                    min="0"
                    step="50"
                    oninput={handleDelayInput}
                />
                <span class="field-hint">Milliseconds between each step</span>
            </label>
        </div>
    </div>

    <hr class="hr m-0" />

    <!-- Section 2: Actions with inline search -->
    <div class="seq-section flex-1 min-h-0 flex flex-col">
        <div class="section-header shrink-0 flex flex-col gap-2 px-2 py-2">
            <div class="flex items-center justify-between">
                <span class="text-xs font-semibold text-primary-600-400">Actions</span>
                <span class="text-xs text-surface-500-400">{stepLabel}</span>
            </div>
            <ActionCombobox onSelect={handleAddStep} />
        </div>
        <div class="steps-list-wrap">
            {#if stepCount === 0}
                <p class="text-xs text-surface-500-400 m-0 px-2 py-2 italic">
                    No steps yet — add actions above.
                </p>
            {:else}
                <!-- svelte-ignore a11y_no_static_element_interactions -->
                <div
                    use:dndzone={{ items: orderedSteps, flipDurationMs: 150 }}
                    onconsider={handleDndConsider}
                    onfinalize={handleDndFinalize}
                    class="px-2 py-2 flex flex-col gap-1"
                >
                    {#each orderedSteps as ordered, index (ordered.id)}
                        <div class="seq-row flex items-center gap-1">
                            <GripVerticalIcon class="size-4 text-surface-500-400 shrink-0" style="cursor: grab;" />
                            <span class="seq-num text-xs text-surface-500-400 shrink-0">{index + 1}</span>
                            <span class="text-sm flex-1 min-w-0 truncate">{resolveStepLabel(ordered.step, configuratorStore.states)}</span>
                            <span class="text-xs text-surface-500-400 shrink-0">{resolveStepDeviceName(ordered.step)}</span>
                            <button
                                class="btn-icon hover:preset-tonal shrink-0"
                                title="Remove step"
                                onclick={() => handleRemoveStep(ordered.id)}
                            >
                                <XIcon class="size-3" />
                            </button>
                        </div>
                    {/each}
                </div>
            {/if}
        </div>
    </div>

    <!-- Footer -->
    <div class="flex items-center border-t border-surface-200-800 px-2 py-2 shrink-0">
        <button class="btn btn-sm hover:preset-tonal" onclick={handleBackToSingleClick}>
            ✕ Back to single action
        </button>
    </div>

</div>

<!-- Discard confirmation (only for anonymous multi-step sequences) -->
<Dialog
    open={confirmDialogOpen}
    onOpenChange={(details) => { confirmDialogOpen = details.open; }}
>
    <Portal>
        <Dialog.Backdrop class="fixed inset-0 z-50 bg-surface-950/50" />
        <Dialog.Positioner class="fixed inset-0 z-50 flex justify-center items-center p-4">
            <Dialog.Content class="card bg-surface-100-900 w-80 p-4 space-y-4 shadow-xl">
                <Dialog.Title class="text-base font-semibold">Discard sequence?</Dialog.Title>
                <p class="text-sm m-0">
                    This will discard {stepCount - 1} step{stepCount - 1 === 1 ? '' : 's'}. Continue?
                </p>
                <footer class="flex justify-end gap-2">
                    <Dialog.CloseTrigger class="btn btn-sm hover:preset-tonal">Cancel</Dialog.CloseTrigger>
                    <button class="btn btn-sm preset-filled-primary-500" onclick={doBackToSingle}>Discard</button>
                </footer>
            </Dialog.Content>
        </Dialog.Positioner>
    </Portal>
</Dialog>

<style>
    .field-hint {
        font-size: 0.75rem;
        color: light-dark(var(--color-surface-500), var(--color-surface-400));
    }

    .section-header {
        border-bottom: 1px solid light-dark(var(--color-surface-200), var(--color-surface-700));
    }

    .seq-section {
        border-bottom: 1px solid light-dark(var(--color-surface-200), var(--color-surface-700));
    }

    .seq-section:last-of-type { border-bottom: none; }

    .steps-list-wrap {
        flex: 1 1 0;
        min-height: 0;
        overflow-y: auto;
    }

    .seq-row {
        padding: 0.25rem 0.5rem;
        border: 1px solid light-dark(var(--color-surface-200), var(--color-surface-700));
        border-radius: var(--radius-base);
        cursor: grab;
        user-select: none;
        background: light-dark(var(--color-surface-50), var(--color-surface-900));
        transition: opacity 0.1s, border-color 0.1s, background-color 0.1s;
    }

    .seq-row:active { cursor: grabbing; }

    .seq-num {
        min-width: 1rem;
        text-align: right;
    }
</style>
