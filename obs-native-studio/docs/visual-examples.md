# OBS visual examples

AI is optional here.
OBS runs the show.
The Lua script controls scenes.
You press prepared cue keys.

## Teaching flow

```mermaid
flowchart LR
    A["Presenter"] --> B["Board"]
    B --> C["Question"]
    C --> D["Answer"]
    D --> E["Contrast"]
    E --> F["Presenter"]
```

```text
┌─────────────────────────────────────┐
│             YOUR CAMERA             │
│                                     │
│  ┌───────────────────────────────┐  │
│  │ Present perfect               │  │
│  │ I've lived here five years.   │  │
│  └───────────────────────────────┘  │
└─────────────────────────────────────┘
```

## Tutorial flow

```mermaid
flowchart TD
    A["Camera opening"] --> B["Screen capture"]
    B --> C["Detail crop"]
    C --> D["Before and after"]
    D --> E["Camera closing"]
```

```text
┌───────────────────┬─────────────────┐
│ BEFORE            │ AFTER           │
│ Original image    │ Edited image    │
└───────────────────┴─────────────────┘
```

## Privacy flow

```mermaid
sequenceDiagram
    participant Y as You
    participant O as OBS
    participant P as Privacy
    participant A as Audio

    Y->>O: Press Privacy
    O->>P: Cut picture
    O->>A: Mute microphone
    O->>A: Mute application
    O->>A: Mute music
    Y->>O: Press Resume
    O->>P: Return picture
    O->>A: Keep audio muted
    Y->>O: Open microphone
    O->>A: Restore microphone
```

```text
┌─────────────────────────────────────┐
│               PAUSED                │
│             Audio muted             │
└─────────────────────────────────────┘
```

## Complete recording flow

```mermaid
flowchart TD
    A["Prepare episode"] --> B["Arm show"]
    B --> C["Privacy slate"]
    C --> D["Resume picture"]
    D --> E["Open microphone"]
    E --> F["Record"]
    F --> G["Press cue"]
    G --> H["Mark mistake"]
    H --> I["Continue"]
    I --> J["End scene"]
    J --> K["Stop recording"]
```

## Scene layers

```mermaid
flowchart TB
    S["Current scene"] --> B["Background"]
    S --> C["Camera or screen"]
    S --> G["Shared graphics"]
    G --> T["Cue title"]
    G --> L["Cue text"]
    G --> M["Motion"]
```

The shared graphics layer saves work.
You change text once.
All scenes reuse it.

## Editing reduction

```mermaid
flowchart LR
    A["Prepare once"] --> B["Record live"]
    B --> C["Mark mistakes"]
    C --> D["Light Resolve edit"]
```

Resolve still handles mistakes.
OBS handles repeated work.

- Rebuilding titles.
- Rebuilding layouts.
- Adding basic zooms.
- Creating comparison cards.
- Cutting privacy scenes.
- Muting audio manually.
