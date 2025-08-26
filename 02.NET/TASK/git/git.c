#include "git.h"
#include "onenet.h"
#if OLED // OLED文件存在
#include "oled.h"
#endif
#include "dht11.h"
#include "bh1750.h"
#include "adc.h"
#include "led.h"
#include "relay.h"  
#include "key.h"  
#include "sg90.h"
#include "delay.h"

//  C库
#include "cjson.h"
#include <string.h>
#include <stdio.h>

Data_TypeDef Data_init;						  // 设备数据结构体
Threshold_Value_TypeDef threshold_value_init; // 设备阈值设置结构体
Device_Satte_Typedef device_state_init;		  // 设备状态
Pwd_Box_Typedef box_pwd_init;				  // 设备密码

DHT11_Data_TypeDef DHT11_Data;
U8 key_num = 0;
U8 key_cope[4] = {0};

// 获取数据参数
mySta Read_Data(Data_TypeDef *Device_Data)
{
//	Read_DHT11(&DHT11_Data); //获取温湿度数据
	Read_DHT11(&DHT11_Data); //获取温湿度数据
	Device_Data->light = getValue();	
	return MY_SUCCESSFUL;
}
// 初始化
mySta Reset_Threshole_Value(Threshold_Value_TypeDef *threshold_value, Device_Satte_Typedef *device_state)
{
	// 阈值定义
	threshold_value->threshold_temperatuer_max = 28;
	threshold_value->threshold_temperatuer_min = 23;
	// 状态重置
	device_state->water_state = 0;
	// 阈值定义

	// 状态重置
	device_state->open = 0;
	return MY_SUCCESSFUL;
}
// 更新OLED显示屏中内容
mySta Update_oled_massage()
{
#if OLED // 是否打开
	char str[50];
	// 更新OELD显示屏数据
	sprintf(str, "---------------");
	OLED_ShowString(0, 0, (unsigned char *)str, 16);
	sprintf(str, "temp: %02d.%02d", DHT11_Data.temp_int,DHT11_Data.temp_deci);
	OLED_ShowString(10, 16, (unsigned char *)str, 16);
	sprintf(str, "humi: %02d.%02d", DHT11_Data.humi_int, DHT11_Data.humi_deci);
	OLED_ShowString(10, 32, (unsigned char *)str, 16);
	sprintf(str, "light: %03d", Data_init.light);
	OLED_ShowString(10, 48, (unsigned char *)str, 16);
	OLED_Refresh(); // 开启显示
#endif

	return MY_SUCCESSFUL;
}

// 更新设备状态
mySta Update_device_massage()
{
	
	if(Data_init.Flage){
		if (device_state_init.water_state)
		{
			RELAY4_ON;
		}
		else if (!device_state_init.water_state)
		{
			RELAY4_OFF;
		}
		
	}else{
	// 所有操作只执行一次，节约系统资源,
		if (device_state_init.water_state && DHT11_Data.temp_int<threshold_value_init.threshold_temperatuer_max)
		{
			// 关水泵
			device_state_init.water_state = 0;
			RELAY4_OFF;

		}
		else if (!device_state_init.water_state && DHT11_Data.temp_int>threshold_value_init.threshold_temperatuer_max)
		{
			// 开水
			device_state_init.water_state = 1;
			RELAY4_ON;

		}
	}
	if (Data_init.App)
	{
		switch (Data_init.App)
		{
		case 2:
			OneNet_SendMqtt(2); // 发送数据到APP
			break;
		case 3:
			OneNet_SendMqtt(3); // 发送数据到APP
			break;
		case 4:
			OneNet_SendMqtt(4); // 发送数据到APP
			break;
		default:
			break;
		}
		Data_init.App = 0;
	}

	return MY_SUCCESSFUL;
}

// 自动关闭舵机
void Automation_Close(void)
{

}
// 检测按键是否按下
static U8 num_on = 0;
static U8 key_old = 0;
void Check_Key_ON_OFF()
{
	U8 key;
	key = KEY_Scan(1);
	// 与上一次的键值比较 如果不相等，表明有键值的变化，开始计时
	if (key != 0 && num_on == 0)
	{
		key_old = key;
		num_on = 1;
	}
	if (key != 0 && num_on >= 1 && num_on <= Key_Scan_Time) // 25*10ms
	{
		num_on++; // 时间记录器
	}
	if (key == 0 && num_on > 0 && num_on < Key_Scan_Time) // 短按
	{
		switch (key_old)
		{
		case KEY1_PRES:
			printf("Key1_Short\n");

			break;
		case KEY2_PRES:
			printf("Key2_Short\n");
		

			break;
		case KEY3_PRES:
			printf("Key3_Short\n");
		
			break;

		default:
			break;
		}
		num_on = 0;
	}
	else if (key == 0 && num_on >= Key_Scan_Time) // 长按
	{
		switch (key_old)
		{
		case KEY1_PRES:
			printf("Key1_Long\n");
	

			break;
		case KEY2_PRES:
			printf("Key2_Long\n");
		
			break;
		case KEY3_PRES:
			printf("Key3_Long\n");

			break;
		default:
			break;
		}
		num_on = 0;
	}
}
// 解析json数据
mySta massage_parse_json(char *message)
{

	cJSON *cjson_test = NULL; // 检测json格式
	cJSON *cjson_data = NULL; // 数据
	const char *massage;
	// 定义数据类型
	u8 cjson_cmd; // 指令,方向

	/* 解析整段JSO数据 */
	cjson_test = cJSON_Parse(message);
	if (cjson_test == NULL)
	{
		// 解析失败
		printf("parse fail.\n");
		return MY_FAIL;
	}

	/* 依次根据名称提取JSON数据（键值对） */
	cjson_cmd = cJSON_GetObjectItem(cjson_test, "cmd")->valueint;
	/* 解析嵌套json数据 */
	cjson_data = cJSON_GetObjectItem(cjson_test, "data");

	switch (cjson_cmd)
	{
	case 0x01: // 消息包
	
		Data_init.Flage = cJSON_GetObjectItem(cjson_data, "Flage")->valueint;
		Data_init.App=2;
		break;
	case 0x02: // 消息包
		Data_init.App=3;
		threshold_value_init.threshold_temperatuer_max = cJSON_GetObjectItem(cjson_data, "temp_v")->valueint;
		break;
	case 0x03: // 数据包
		Data_init.App=4;
		device_state_init.water_state = cJSON_GetObjectItem(cjson_data, "Water_Pump")->valueint;
		break;
	case 0x04: // 数据包
		Data_init.App=4;
		break;
	default:
		break;
	}

	/* 清空JSON对象(整条链表)的所有数据 */
	cJSON_Delete(cjson_test);

	return MY_SUCCESSFUL;
}
