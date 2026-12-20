#ifdef ANDROID
#include <jni.h>
#include "alMain.h"
#include "apportable_openal_funcs.h"

static JavaVM *javaVM = NULL;
JavaVM *GetJavaVM();

jint android_JNI_OnLoad(JavaVM *vm, void *reserved) {
	BackendFuncs func_list;
	if (apportableOpenALFuncs.alc_android_set_java_vm) {
		apportableOpenALFuncs.alc_android_set_java_vm(vm);
	}
	javaVM = vm;
	return JNI_VERSION_1_4;
}

void OpenAL_Android_Init()
{
	javaVM = GetJavaVM();
	android_JNI_OnLoad(javaVM, NULL);
}

JavaVM *alcGetJavaVM(void) {
	if (!javaVM)
		OpenAL_Android_Init();
	return javaVM;
}



void JNICALL JNI_OnUnload (JavaVM *vm, void *reserved)
{
	if (apportableOpenALFuncs.alc_android_set_java_vm) {
		apportableOpenALFuncs.alc_android_set_java_vm(NULL);
	}
}

ALC_API void ALC_APIENTRY alcSuspend(void) {
	if (apportableOpenALFuncs.alc_android_suspend) {
		apportableOpenALFuncs.alc_android_suspend();
	}
}

ALC_API void ALC_APIENTRY alcResume(void) {
	if (apportableOpenALFuncs.alc_android_resume) {
		apportableOpenALFuncs.alc_android_resume();
	}
}

#endif
