import json

F = ".omo/senpi-task/children/st_01a10600/sessions/st_01a10600/2026-10-04T08-20-33.828Z_9c5af0b6-71ad-4182-98c3-240ea6c4c238.jsonl"

with open(F) as fh:
    lines = fh.readlines()

print(f"Total lines: {len(lines)}")

for i, line in enumerate(lines):
    try:
        obj = json.loads(line)
        msg = obj.get("message", {})
        if msg.get("role") != "toolResult":
            continue
        tool_name = msg.get("toolName", "")
        content = msg.get("content", [])
        for c in content:
            if isinstance(c, dict) and c.get("type") == "text":
                text = c.get("text", "")
                if "#ifndef SETTINGS_H" in text and "version = 4" in text:
                    print(f"=== LINE {i+1}: Settings.h content (len={len(text)}) ===")
                    print(text[:5000])
                    print("=== END ===\n")
                elif "previousVolume" in text and "applySettingsToAudio" in text:
                    print(f"=== LINE {i+1}: main.cpp content (len={len(text)}) ===")
                    print(text[:5000])
                    print("=== END ===\n")
                elif "void applyPan" in text or "void applyReverbTime" in text:
                    print(f"=== LINE {i+1}: SamplePlayer/EffectsProcessor content (len={len(text)}) ===")
                    print(text[:5000])
                    print("=== END ===\n")
    except:
        pass