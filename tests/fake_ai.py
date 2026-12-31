"""A stand-in for the AI service, for tests: python3 tests/fake_ai.py PORT "Name to press|or this one" ["text to type" "Name of the text box"]
It answers like an OpenAI-compatible API: first a plan for the named things in the list the pet sent, then done. Prints what it was asked.
With THEN="text" it goes on after that: waits until a text box is on the screen and types the text there.
With EYES=file.jpg it first asks to look at the screen, and keeps the picture it gets there."""
import base64, json, os, re, sys
from http.server import BaseHTTPRequestHandler, HTTPServer

port, press = int(sys.argv[1]), sys.argv[2]
write, box = (sys.argv[3], sys.argv[4]) if len(sys.argv) > 4 else (None, None)
planned = [False]
eyes = os.environ.get("EYES")
then, typed = os.environ.get("THEN"), [0]

class H(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_POST(self):
        q = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        said = q["messages"][-1]["content"]
        if isinstance(said, list):
            pics = [p["image_url"]["url"] for p in said if p["type"] == "image_url"]          # the last ones it saw, then the one of now
            pic = base64.b64decode(pics[-1].split("base64,")[1]); said = "\n".join(p["text"] for p in said if p["type"] == "text")
            open(eyes, "wb").write(pic); print("PICTURE", len(pic), "bytes, of", len(pics), flush=True)
        print(said, flush=True)
        here = {m[2].strip(): m for m in re.findall(r"^(\d+) ([a-z ]+): (.*?)(?: @(-?\d+),(-?\d+))?$", said, re.M)}
        find = lambda want: next((m for w in want.split("|") for n, m in here.items() if n.startswith(w)), None)      # the first name comes first
        a, b = find(press), find(box) if box else None
        if eyes and not os.path.exists(eyes):
            answer = {"say": "let me look", "actions": [{"do": "look"}], "done": False}
        elif "how are you" in said and "draw a house" not in said:       # (later requests still have this one in their history)
            answer = {"say": "fine thanks", "actions": [], "done": True}
        elif "draw a house" in said and "run it" in said and "typing area" not in said.split("</screen>")[0].split("<screen>")[-1]:
            answer = {"say": "loading", "actions": [{"do": "wait", "after": 3}], "done": False}          # (the notebook still has "run it" in it: the terminal is what he draws on)
        elif "draw a house" in said:
            answer = {"say": "a house", "actions": [{"do": "draw", "lines": [[10, 90, 10, 50, 90, 50, 90, 90, 10, 90], [10, 50, 50, 15, 90, 50], [40, 90, 40, 70, 55, 70, 55, 90]], "circles": [[72, 68, 8]]}], "done": True}
        elif "run it" in said:                       # a terminal: no text box, only a typing area
            area = next((m for m in here.values() if m[2].startswith("typing area")), None)
            ran = 'Type "touch' in said or 'touch cw_ok' in said.split("</screen>")[0].split("<screen>")[-1]
            answer = {"say": "done", "actions": [], "done": True} if ran else {"say": "running it", "actions": [{"do": "click", "target": int(area[0])}, {"do": "type", "text": "touch cw_ok"}, {"do": "key", "key": "enter"}], "done": False} if area \
                else {"say": "loading", "actions": [{"do": "wait", "after": 3}], "done": False}
        elif a and not planned[0]:
            planned[0] = True
            do = [{"do": "click", "target": int(b[0])}, {"do": "type", "text": write}] if b else []
            do.append({"do": "click", "target": int(a[0])})
            answer = {"say": "on it", "actions": do, "done": not then}
        elif then and typed[0] < 10:                  # waits for a text box, then types
            typed[0] += 1
            boxes = [m for m in here.values() if m[1] == "text box"]
            if boxes:
                typed[0] = 9
                answer = {"say": "typing", "actions": [{"do": "click", "target": int(boxes[0][0])}, {"do": "type", "text": then}], "done": True}
            else:
                answer = {"say": "loading", "actions": [{"do": "wait", "after": 3}], "done": False}
        else:
            answer = {"say": "done" if planned[0] else "i can't find it", "actions": [], "done": True}
        print("ANSWER", json.dumps(answer), flush=True)
        body = json.dumps({"choices": [{"message": {"role": "assistant", "content": json.dumps(answer)}}]}).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

HTTPServer(("0.0.0.0", port), H).serve_forever()
