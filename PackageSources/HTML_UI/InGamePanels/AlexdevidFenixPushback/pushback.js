(() => {
    const tag = '[FenixPushback]';
    const base = 'coui://html_ui/InGamePanels/AlexdevidFenixPushback/';
    const endpoint = 'http://localhost:8083/graphql';
    const states = { straight: 0, left: 1, right: 2, stop: 3 };
    const own = (obj, key) => Object.prototype.hasOwnProperty.call(obj, key);

    function request(method, url, body) {
        return new Promise((resolve, reject) => {
            const xhr = new XMLHttpRequest();
            xhr.open(method, url);
            xhr.timeout = 4000;
            if (body !== undefined) xhr.setRequestHeader('Content-Type', 'application/json');
            xhr.onload = () => {
                try {
                    // Coherent may return status 0 for local coui resources.
                    if (xhr.status !== 200 && !(method === 'GET' && xhr.status === 0)) {
                        throw new Error('HTTP ' + xhr.status);
                    }
                    const result = JSON.parse(xhr.responseText);
                    if (result.errors) throw new Error(JSON.stringify(result.errors));
                    resolve(result);
                } catch (error) { reject(error); }
            };
            xhr.onerror = () => reject(new Error('Connection failed: ' + url));
            xhr.ontimeout = () => reject(new Error('Request timed out: ' + url));
            xhr.send(body === undefined ? null : JSON.stringify(body));
        });
    }

    function write(type, name, value) {
        return request('POST', endpoint, {
            query: `mutation { dataRef { write${type}(name: "${name}", value: ${value}) } }`
        });
    }

    async function execute(action) {
        if (own(states, action)) {
            await write('Int', 'groundservice.pushback', states[action]);
            await write('Bool', 'groundservice.pushback.wait', action === 'stop');
        } else {
            await write('Bool', 'groundservice.pushback.wait', action === 'connect');
        }
        console.log(tag, action);
    }

    async function init() {
        const config = await request('GET', base + 'config.json');
        const keys = {};
        for (const action of [...Object.keys(states), 'connect', 'disconnect']) {
            const key = config[action];
            if (!Number.isInteger(key) || key <= 0 || own(keys, key)) {
                throw new Error('Invalid or duplicate key for ' + action);
            }
            keys[key] = action;
        }
        let queue = Promise.resolve();
        window.addEventListener('keydown', e => {
            const target = e.target;
            if (e.repeat || e.ctrlKey || e.altKey || e.shiftKey || e.metaKey || !own(keys, e.keyCode)) return;
            if (target && (target.isContentEditable || /^(INPUT|TEXTAREA|SELECT)$/.test(target.tagName))) return;
            e.preventDefault();
            const action = keys[e.keyCode];
            queue = queue.then(() => execute(action)).catch(error => console.error(tag, error));
        }, true);
        console.log(tag, 'Loaded', config);
    }
    init().catch(error => console.error(tag, 'Initialization failed', error));
})();
