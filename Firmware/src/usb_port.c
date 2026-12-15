#include "usb_mouse.h"
#include "usbd_core.h"
#include "usbd_hid.h"

extern USBD_DescriptorsTypeDef mouse_descriptors;

static USBD_HandleTypeDef usb;
static PCD_HandleTypeDef pcd;
static uint8_t transfer[sizeof(MouseReport)];
static USBD_HID_HandleTypeDef class_storage;

_Static_assert(sizeof(MouseReport) == HID_EPIN_SIZE, "ST mouse descriptor reports 4 bytes");

void *usb_class_alloc(size_t bytes)
{
    return bytes <= sizeof(class_storage) ? &class_storage : NULL;
}

void usb_class_free(void *memory)
{
    (void)memory;
}

bool usb_mouse_init(void)
{
    return USBD_Init(&usb, &mouse_descriptors, 0) == USBD_OK &&
           USBD_RegisterClass(&usb, &USBD_HID) == USBD_OK &&
           USBD_Start(&usb) == USBD_OK;
}

bool usb_mouse_connected(void)
{
    return ((volatile USBD_HandleTypeDef *)&usb)->dev_state == USBD_STATE_CONFIGURED;
}

bool usb_mouse_send(MouseReport report)
{
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();
    bool sent = false;
    USBD_HID_HandleTypeDef *hid = usb.pClassDataCmsit[usb.classId];
    if (usb.dev_state == USBD_STATE_CONFIGURED && hid != NULL && hid->state == USBD_HID_IDLE) {
        memcpy(transfer, &report, sizeof(transfer));
        hid->state = USBD_HID_BUSY;
        sent = USBD_LL_Transmit(&usb, HID_EPIN_ADDR, transfer, sizeof(transfer)) == USBD_OK;
        if (!sent) {
            hid->state = USBD_HID_IDLE;
        }
    }
    __set_PRIMASK(primask);
    return sent;
}

static USBD_StatusTypeDef status(HAL_StatusTypeDef state)
{
    if (state == HAL_OK) {
        return USBD_OK;
    }
    return state == HAL_BUSY ? USBD_BUSY : USBD_FAIL;
}

void HAL_PCD_MspInit(PCD_HandleTypeDef *handle)
{
    (void)handle;
    HAL_PWREx_EnableUSBVoltageDetector();
    __HAL_RCC_USB_OTG_HS_CLK_ENABLE();
    HAL_NVIC_SetPriority(OTG_HS_IRQn, 2, 0);
    HAL_NVIC_EnableIRQ(OTG_HS_IRQn);
}

void OTG_HS_IRQHandler(void)
{
    HAL_PCD_IRQHandler(&pcd);
}

void HAL_PCD_SetupStageCallback(PCD_HandleTypeDef *handle)
{
    USBD_LL_SetupStage(handle->pData, (uint8_t *)handle->Setup);
}
void HAL_PCD_DataOutStageCallback(PCD_HandleTypeDef *handle, uint8_t ep)
{
    USBD_LL_DataOutStage(handle->pData, ep, handle->OUT_ep[ep].xfer_buff);
}
void HAL_PCD_DataInStageCallback(PCD_HandleTypeDef *handle, uint8_t ep)
{
    USBD_LL_DataInStage(handle->pData, ep, handle->IN_ep[ep].xfer_buff);
}
void HAL_PCD_ResetCallback(PCD_HandleTypeDef *handle)
{
    USBD_LL_SetSpeed(handle->pData, USBD_SPEED_FULL);
    USBD_LL_Reset(handle->pData);
}
void HAL_PCD_SOFCallback(PCD_HandleTypeDef *handle)
{
    USBD_LL_SOF(handle->pData);
}
void HAL_PCD_SuspendCallback(PCD_HandleTypeDef *handle)
{
    USBD_LL_Suspend(handle->pData);
}
void HAL_PCD_ResumeCallback(PCD_HandleTypeDef *handle)
{
    USBD_LL_Resume(handle->pData);
}
void HAL_PCD_ConnectCallback(PCD_HandleTypeDef *handle)
{
    USBD_LL_DevConnected(handle->pData);
}
void HAL_PCD_DisconnectCallback(PCD_HandleTypeDef *handle)
{
    USBD_LL_DevDisconnected(handle->pData);
}

USBD_StatusTypeDef USBD_LL_Init(USBD_HandleTypeDef *dev)
{
    pcd.Instance = USB_OTG_HS;
    pcd.pData = dev;
    dev->pData = &pcd;
    pcd.Init = (PCD_InitTypeDef){
        .dev_endpoints = 9, .speed = PCD_SPEED_FULL, .phy_itface = USB_OTG_EMBEDDED_PHY,
        .dma_enable = DISABLE, .Sof_enable = DISABLE, .low_power_enable = DISABLE,
        .lpm_enable = DISABLE, .vbus_sensing_enable = DISABLE, .use_dedicated_ep1 = DISABLE,
    };
    if (HAL_PCD_Init(&pcd) != HAL_OK || HAL_PCDEx_SetRxFiFo(&pcd, 0x100) != HAL_OK ||
        HAL_PCDEx_SetTxFiFo(&pcd, 0, 0x40) != HAL_OK ||
        HAL_PCDEx_SetTxFiFo(&pcd, 1, 0x20) != HAL_OK) {
        return USBD_FAIL;
    }
    return USBD_OK;
}

USBD_StatusTypeDef USBD_LL_DeInit(USBD_HandleTypeDef *dev)
{
    return status(HAL_PCD_DeInit(dev->pData));
}
USBD_StatusTypeDef USBD_LL_Start(USBD_HandleTypeDef *dev)
{
    return status(HAL_PCD_Start(dev->pData));
}
USBD_StatusTypeDef USBD_LL_Stop(USBD_HandleTypeDef *dev)
{
    return status(HAL_PCD_Stop(dev->pData));
}
USBD_StatusTypeDef USBD_LL_OpenEP(USBD_HandleTypeDef *dev, uint8_t addr, uint8_t type, uint16_t size)
{
    return status(HAL_PCD_EP_Open(dev->pData, addr, size, type));
}
USBD_StatusTypeDef USBD_LL_CloseEP(USBD_HandleTypeDef *dev, uint8_t addr)
{
    return status(HAL_PCD_EP_Close(dev->pData, addr));
}
USBD_StatusTypeDef USBD_LL_FlushEP(USBD_HandleTypeDef *dev, uint8_t addr)
{
    return status(HAL_PCD_EP_Flush(dev->pData, addr));
}
USBD_StatusTypeDef USBD_LL_StallEP(USBD_HandleTypeDef *dev, uint8_t addr)
{
    return status(HAL_PCD_EP_SetStall(dev->pData, addr));
}
USBD_StatusTypeDef USBD_LL_ClearStallEP(USBD_HandleTypeDef *dev, uint8_t addr)
{
    return status(HAL_PCD_EP_ClrStall(dev->pData, addr));
}
uint8_t USBD_LL_IsStallEP(USBD_HandleTypeDef *dev, uint8_t addr)
{
    PCD_HandleTypeDef *handle = dev->pData;
    return (addr & 0x80U) ? handle->IN_ep[addr & 0x7FU].is_stall :
                            handle->OUT_ep[addr & 0x7FU].is_stall;
}
USBD_StatusTypeDef USBD_LL_SetUSBAddress(USBD_HandleTypeDef *dev, uint8_t address)
{
    return status(HAL_PCD_SetAddress(dev->pData, address));
}
USBD_StatusTypeDef USBD_LL_Transmit(USBD_HandleTypeDef *dev, uint8_t addr, uint8_t *data, uint32_t size)
{
    return status(HAL_PCD_EP_Transmit(dev->pData, addr, data, size));
}
USBD_StatusTypeDef USBD_LL_PrepareReceive(USBD_HandleTypeDef *dev, uint8_t addr, uint8_t *data, uint32_t size)
{
    return status(HAL_PCD_EP_Receive(dev->pData, addr, data, size));
}
uint32_t USBD_LL_GetRxDataSize(USBD_HandleTypeDef *dev, uint8_t addr)
{
    return HAL_PCD_EP_GetRxCount(dev->pData, addr);
}
void USBD_LL_Delay(uint32_t ms)
{
    HAL_Delay(ms);
}
