// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include <chiaki/thread.h>
#include <assert.h>
#include <stdio.h>

static void *worker(void *gate)
{
	if(gate)
		assert(WaitForSingleObject(gate, 5000) == WAIT_OBJECT_0);
	return gate;
}

static DWORD count(void)
{
	DWORD handles;
	assert(GetProcessHandleCount(GetCurrentProcess(), &handles));
	return handles;
}

int main(void)
{
	ChiakiThread thread = {0};
	HANDLE gate = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(gate);
	assert(chiaki_thread_create(&thread, worker, gate) == CHIAKI_ERR_SUCCESS);
	assert(chiaki_thread_timedjoin(&thread, NULL, 0) == CHIAKI_ERR_TIMEOUT);
	assert(thread.thread && SetEvent(gate));
	void *result = NULL;
	assert(chiaki_thread_join(&thread, &result) == CHIAKI_ERR_SUCCESS);
	assert(!thread.thread && result == gate);
	assert(chiaki_thread_join(&thread, NULL) == CHIAKI_ERR_THREAD);
	assert(CloseHandle(gate));
	DWORD before = count();
	for(int i = 0; i < 250; ++i)
	{
		assert(chiaki_thread_create(&thread, worker, NULL) == CHIAKI_ERR_SUCCESS);
		ChiakiErrorCode err = i % 2 ? chiaki_thread_join(&thread, NULL)
			: chiaki_thread_timedjoin(&thread, NULL, 5000);
		assert(err == CHIAKI_ERR_SUCCESS && !thread.thread);
	}
	DWORD after = count();
	printf("250 joins: %lu -> %lu handles\n", (unsigned long)before, (unsigned long)after);
	assert(after <= before + 2);
	return 0;
}
