(() => {
    if (window.alexdevidPushbackBootstrap) return;
    window.alexdevidPushbackBootstrap = true;

    const theme = 'GAMEPLAY';
    const duration = 4000;


    function notificationId(message) {
        let hash = 0;
        for (let i = 0; i < message.length; i++) {
            hash = (Math.imul(hash, 31) + message.charCodeAt(i)) >>> 0;
        }
        return 700000 + hash % 200000;
    }

    try {
        const notifications = RegisterViewListener('JS_LISTENER_NOTIFICATIONS');
        const listener = RegisterViewListener('JS_LISTENER_COMM_BUS');
        const sounds = RegisterViewListener('JS_LISTENER_SOUND');

        function show(value, style) {
            const message = String(value).replace(/\0/g, '');
            const id = notificationId(message);
            notifications.triggerToAllSubscribers('SendNewNotification', {
                __Type: 'NotificationData',
                id,
                type: 'STACKABLE',
                theme,
                style,
                title: 'Ground crew: ' + message,
                description: '',
                params: {
                    __Type: 'SNotificationParams',
                    title: 'Ground crew',
                    description: message,
                    contentTemplate: '',
                    contentData: JSON.stringify({ header: 'Ground crew', icon: 'ExclamationPoint' }),
                    duration: duration / 1000,
                    buttons: []
                }
            });
            if (style === 'WARNING') {
                sounds.call('PLAY_SOUND', 'UI_NOTIFICATION_POPUP_APPEAR')
                    .catch(error => console.warn('[PushbackNotifications]', error));
            }
        }
        listener.on('alexdevid.pushback.message', value => show(value, 'INFO'));
        listener.on('alexdevid.pushback.warning', value => show(value, 'WARNING'));
        listener.on('alexdevid.pushback.hide', value => {
            const message = String(value).replace(/\0/g, '');
            notifications.triggerToAllSubscribers('HideNotification', 'STACKABLE', theme, notificationId(message));
        });
    } catch (error) {
        console.error('[PushbackNotifications]', error);
    }
})();
