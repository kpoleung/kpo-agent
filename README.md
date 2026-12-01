# KPO Agent

Start Grok Build, or local Hermes with a model from Hermes' own list. The default model is Ollama Cloud · minimax-m3.1-flash.

![KPO Agent with Hermes selected](screenshot.png)

The app is its own program. An Omarchy update does not replace it. Install again from this repository when you want a newer copy.

## Shortcuts

| Key | Action |
| --- | --- |
| Space | Start the selected agent |
| G | Grok Build |
| H | Hermes |
| Q | Quit |
| ? | Show or hide the shortcut list |

## Install

```sh
git clone https://github.com/kpoleung/kpo-agent.git
cd kpo-agent
./bin/install
```

`./bin/test` builds the tests and runs them offscreen. `./bin/build` writes `build/kpo-agent`.

`kpo-agent show` prints the saved choice and the model list as JSON. `kpo-agent plan grok` and `kpo-agent plan hermes <provider> <model>` print the launch command without starting it. A model that is not in the Hermes list is refused.

The choice is saved in `~/.config/kpo-agent/launch.json`. If that file is missing, the app reads the bar plugin's `~/.config/omarchy/plugins/kpo.agents/launch.json` once.
