/* The entire body of each of these hooks is RET in the retail build.
   They neither set a result nor consume arguments on the stack. */

/* No direct callers in the listing. */
void text_start_hook(void) {}

/* Called before camera and screen transitions. */
void transition_hook(void) {}

/* Window procedure and display setup call sites. */
void window_event_hook(void) {}
void display_status_hook(void) {}

/* Initial handlers in the Watcom runtime's callback tables. */
void runtime_event_hook(void) {}
void single_thread_lock_hook(void) {}
void float_context_hook(void) {}
void thread_exit_hook(void) {}
void runtime_cleanup_hook(void) {}
void thread_data_hook(void) {}
